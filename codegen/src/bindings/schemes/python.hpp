#pragma once

// INFO: The text of bindings/python/whitaker_generated.inc: a Python binding of what whitaker.hpp tags
//  WHITAKER_TAG(bind). Everything comes from the declarations (reflect.hpp), so tagging a function is all a new one
//  needs. Python gets copies, so nothing it holds can go stale. A ReadingDetail struct is a class holding one copy,
//  each field converted when it is read. Every other struct is a record of copies.
#include "bindings/reflect.hpp"
#include "util/reflect_util.hpp"

#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace bindings::python {

// INFO: `expression` of `type` as a Python object.
consteval std::string toPython(const info type, const std::string& expression) {
  return written(&Out::python, type, expression);
}
static_assert(complete(&Out::python));

consteval std::string countedList(const info element, const std::string& name, const std::string& count) {
  return "[&] { py::list items; for (std::size_t i = 0; i < value." + count + "; ++i) items.append(" +
         toPython(element, "value." + name + "[i]") + "); return items; }()";
}

// INFO: A pointer or an array is a list of as many as the field beside it counts. A pointer without one is one thing;
//  an array without one is all of it.
consteval std::string fieldExpression(const info owner, const info field) {
  using namespace std::meta;
  const info type = clean(type_of(field));
  const std::string name{identifier_of(field)};
  const std::string count = counter(owner, field);
  if (is_pointer_type(type) && !isText(type))
    return count.empty() ? toPython(remove_pointer(type), "*value." + name)
                         : countedList(remove_pointer(type), name, count);
  if (is_array_type(type) && !count.empty())
    return countedList(remove_extent(type), name, count);
  return toPython(type, "value." + name);
}

consteval std::string pyArguments(const info function, const std::size_t first = 0) {
  using namespace std::meta;
  std::string out{};
  const auto parameters = parameters_of(function);
  for (std::size_t i = first; i < parameters.size(); ++i)
    out += ", py::arg(\"" + std::string{identifier_of(parameters[i])} + "\")" +
           (has_default_argument(parameters[i]) ? " = " + spelled(type_of(parameters[i])) + "{}" : "");
  return out;
}

// INFO: A tagged call as Python spells it, as a method of its class's object when it takes one.
consteval std::string call(const info function) {
  using namespace std::meta;
  const auto parameters = parameters_of(function);
  const info owner = ownerOf(function);
  const std::size_t first = owner != info{} ? 1 : 0;
  std::string list;
  for (std::size_t i = first; i < parameters.size(); ++i)
    list += (list.empty() ? "" : ", ") + std::string{identifier_of(parameters[i])};
  return (owner != info{} ? instanceName(owner) : "whitakerlib") + "." + std::string{identifier_of(function)} + "(" +
         list + ")";
}

consteval std::string functionBody(const info function, const std::string& call) {
  using namespace std::meta;
  if (clean(return_type_of(function)) == ^^void)
    return call + ";";
  return "return " + toPython(return_type_of(function), call) + ";";
}

consteval std::string enumBinding(const info type) {
  using namespace std::meta;
  const std::string full{display_string_of(type)};
  std::string out = "  py::enum_<" + full + ">(m, \"" + std::string{identifier_of(type)} + "\")";
  for (const info e : enumerators_of(type)) {
    const std::string name{identifier_of(e)};
    out += "\n      .value(\"" + name + "\", " + full + "::" + name + ")";
  }
  if (util::isReaderFacing(type))
    out += "\n      .def_property_readonly(\"label\", [](" + full + " value) { return latin::label(value); })";
  return out + ";\n";
}

// INFO: A ReadingDetail struct's field as a read-only property. A struct field is a reference into its holder, and
//  the rest is converted.
consteval std::string property(const info owner, const info field) {
  using namespace std::meta;
  const std::string type = spelled(owner), name{identifier_of(field)};
  const info t = clean(type_of(field));
  if (isDetailStruct(t))
    return "py::cpp_function([](const " + type + "& value) -> const " + spelled(t) + "& { return value." + name +
           "; }, py::return_value_policy::reference_internal)";
  return "[](const " + type + "& value) { return " + fieldExpression(owner, field) + "; }";
}

// INFO: A ReadingDetail struct's class. It prints and compares as its record.
consteval std::string detailClass(const info s) {
  using namespace std::meta;
  const std::string type = spelled(s);
  std::string out = "  py::class_<" + type + ">(m, \"" + std::string{identifier_of(s)} + "\")";
  for (const info f : fieldsOf(s))
    out += "\n      .def_property_readonly(\"" + std::string{identifier_of(f)} + "\", " + property(s, f) + ")";
  out += "\n      .def(\"__repr__\", [](const " + type + "& value) { return py::repr(toRecord(value)); })";
  out += "\n      .def(\"__eq__\", [](const " + type + "& value, const " + type +
         "& other) { return toRecord(value).equal(toRecord(other)); })";
  return out + ";\n";
}

consteval std::string text() {
  using namespace std::meta;
  const std::vector<info> structs = reachableStructs();
  std::string out =
      "// Generated by codegen's write_bindings target from include/whitaker.hpp's WHITAKER_TAG(bind) tags; do not\n"
      "//  edit. gen stops while this file and those declarations disagree\n"
      "//  (check_bindings).\n"
      "// clang-format off\n\n";
  for (const info s : structs)
    out += "py::object toPython(const " + spelled(s) + "& value);\n";
  out += "\n";
  for (const info s : structs) {
    const bool detail = isDetailStruct(s);
    if (detail)
      out += "py::object toPython(const " + spelled(s) + "& value) { return py::cast(value); }\n\n";
    out += "py::object " + std::string{detail ? "toRecord" : "toPython"} + "(const " + spelled(s) +
           "& value) {\n  py::dict fields;\n";
    for (const info f : fieldsOf(s))
      out += "  fields[\"" + std::string{identifier_of(f)} + "\"] = " + fieldExpression(s, f) + ";\n";
    out += "  return record(fields);\n}\n\n";
  }

  out += "void bindGenerated(py::module_& m) {\n";
  for (const info scope : {^^latin, ^^whitaker})
    for (const info e : members_of(scope, unchecked()))
      if (is_type(e) && is_enum_type(e) && has_identifier(e) && !isHandle(e))
        out += enumBinding(e);
  out += "\n";
  for (const info s : detailStructs())
    out += detailClass(s);

  for (const info c : boundClasses()) {
    const std::string type = spelled(c);
    out += "\n  py::class_<" + type + ">(m, \"" + std::string{identifier_of(c)} + "\")\n      .def(py::init<>())";
    for (const info f : taggedFunctions(^^whitaker)) {
      if (ownerOf(f) != c)
        continue;
      const std::string name{identifier_of(f)};
      const std::string list = parameterList(f, 1), arguments = argumentList(f, 1);
      out += "\n      .def(\"" + name + "\", [](" + type + "& self" + (list.empty() ? "" : ", " + list) + ") { " +
             functionBody(f, "whitaker::" + name + "(self" + (arguments.empty() ? "" : ", " + arguments) + ")") + " }" +
             pyArguments(f, 1) + ")";
    }
    out += ";\n";
  }
  out += "\n";
  for (const info f : taggedFunctions(^^whitaker)) {
    if (ownerOf(f) != info{})
      continue;
    const std::string name{identifier_of(f)};
    out += "  m.def(\"" + name + "\", [](" + parameterList(f) + ") { " +
           functionBody(f, "whitaker::" + name + "(" + argumentList(f) + ")") + " }" + pyArguments(f) + ");\n";
  }
  return out + "}\n";
}

constexpr std::string_view kText = std::define_static_string(text());
inline constexpr Output kOutputs[] = {{"bindings/python/whitaker_generated.inc", kText}};

} // namespace bindings::python
