#pragma once

// INFO: The text of bindings/js/whitaker_generated.inc: a JavaScript binding of what whitaker.hpp tags
//  WHITAKER_TAG(bind). JavaScript gets copies (a struct as a plain object, an enum as its name), so nothing it holds
//  can go stale. It has no default arguments: a call with trailing defaults is bound once for each count it can take.
#include "bindings/reflect.hpp"
#include "bindings/schemes/c.hpp"
#include "util/reflect_util.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace bindings::js {

consteval std::string toJs(const info type, const std::string& expression) {
  return written(&Out::js, type, expression);
}
static_assert(complete(&Out::js));

consteval std::string countedList(const info element, const std::string& name, const std::string& count) {
  return "[&] { auto items = val::array(); for (std::size_t i = 0; i < value." + count +
         "; ++i) items.call<void>(\"push\", " + toJs(element, "value." + name + "[i]") + "); return items; }()";
}

consteval std::string fieldExpression(const info owner, const info field) {
  using namespace std::meta;
  const info type = clean(type_of(field));
  const std::string name{identifier_of(field)};
  const std::string count = counter(owner, field);
  if (is_pointer_type(type) && !isText(type))
    return count.empty() ? toJs(remove_pointer(type), "*value." + name)
                         : countedList(remove_pointer(type), name, count);
  if (is_array_type(type) && !count.empty())
    return countedList(remove_extent(type), name, count);
  return toJs(type, "value." + name);
}

// INFO: The parameters from `first` up to `end`, as JavaScript passes them: text as a string, an enum by its name.
consteval std::string jsParameters(const info function, const std::size_t first, const std::size_t end) {
  using namespace std::meta;
  std::string out{};
  const auto parameters = parameters_of(function);
  for (std::size_t i = first; i < end; ++i) {
    const info t = clean(type_of(parameters[i]));
    const bool named = t == dealias(^^std::string_view) || (is_enum_type(t) && !isHandle(t));
    const std::string type = named ? "const std::string&" : spelled(isHandle(t) ? underlying_type(t) : t);
    out += ", " + type + " " + std::string{identifier_of(parameters[i])};
  }
  return out;
}

// INFO: The same parameters passed on to the C++ call: a handle made back from its number, an enum from its name.
consteval std::string jsArguments(const info function, const std::size_t first, const std::size_t end) {
  using namespace std::meta;
  std::string out{};
  const auto parameters = parameters_of(function);
  for (std::size_t i = first; i < end; ++i) {
    const info t = clean(type_of(parameters[i]));
    const std::string name{identifier_of(parameters[i])};
    out += ", " + (isHandle(t)                     ? "static_cast<" + spelled(t) + ">(" + name + ")"
                   : is_enum_type(t)               ? "enumOf<" + spelled(t) + ">(" + name + ")"
                                                   : name);
  }
  return out;
}

consteval std::string call(const info function) {
  using namespace std::meta;
  const auto parameters = parameters_of(function);
  const info owner = ownerOf(function);
  const std::size_t first = owner != info{} ? 1 : 0;
  std::string list;
  for (std::size_t i = first; i < parameters.size(); ++i)
    list += (list.empty() ? "" : ", ") + std::string{identifier_of(parameters[i])};
  return (owner != info{} ? instanceName(owner) : "whitakerLib") + "." + std::string{identifier_of(function)} + "(" +
         list + ")";
}

consteval std::string functionBody(const info function, const std::string& call) {
  using namespace std::meta;
  if (clean(return_type_of(function)) == ^^void)
    return call + ";";
  return "return " + toJs(return_type_of(function), call) + ";";
}

consteval std::string names() {
  using namespace std::meta;
  std::string out{};
  for (const info type : c::cEnums()) {
    const std::string qualified = std::string{identifier_of(parent_of(type))} + "::" + std::string{identifier_of(type)};
    out += util::switchOver(
               type, "[[nodiscard]] constexpr const char* enumName(const " + qualified + " value)", qualified,
               [](const info e) { return "\"" + std::string{identifier_of(e)} + "\""; }, "\"?\"") +
           "\n";
  }
  return out;
}

consteval std::string labels() {
  using namespace std::meta;
  std::string out = "val label(const std::string& type, const std::string& name) {\n";
  for (const info type : c::cEnums()) {
    if (!util::isReaderFacing(type))
      continue;
    const std::string qualified = std::string{identifier_of(parent_of(type))} + "::" + std::string{identifier_of(type)};
    out += "  if (type == \"" + std::string{identifier_of(type)} + "\") {\n";
    for (const info e : enumerators_of(type))
      out += "    if (name == \"" + std::string{identifier_of(e)} + "\") return text(latin::label(" + qualified +
             "::" + std::string{identifier_of(e)} + "));\n";
    out += "  }\n";
  }
  return out + "  return val::null();\n}\n\n";
}

// INFO: How module.cpp's reader finds a value of type. at is the C++ text of its byte offset.
// NOTE: Offsets are written as offsetof, so they are WebAssembly's, not the generator's.
consteval std::string descriptor(const info type, const std::string& name, const std::string& at) {
  using namespace std::meta;
  const info t = clean(type);
  const std::string where = "\"" + name + "\", " + at;
  if (isDetailStruct(t))
    return "nested(" + where + ", layout<" + spelled(t) + ">())";
  if (isText(t) && is_pointer_type(t))
    return "pointedText(" + where + ")";
  if (isText(t))
    return "chars(" + where + ", " + util::decimal(static_cast<unsigned>(extent(t))) + ")";
  if (t == ^^bool)
    return "flag(" + where + ")";
  if (isHandle(t))
    return "number<" + spelled(underlying_type(t)) + ">(" + where + ")";
  if (is_enum_type(t))
    return "named<" + spelled(t) + ">(" + where + ")";
  if (isTypedNumber(t))
    return descriptor(type_of(nonstatic_data_members_of(t, unchecked())[0]), name,
                      at + " + offsetof(" + spelled(t) + ", value)");
  return "number<" + spelled(t) + ">(" + where + ")";
}

// INFO: How the reader finds one field of a ReadingDetail struct. A bit-field is found by the bits its width sets, and
//  a counted array is read as a list.
consteval std::string fieldDescriptor(const info owner, const info field) {
  using namespace std::meta;
  const std::string type = spelled(owner), name{identifier_of(field)}, at = "offsetof(" + type + ", " + name + ")";
  const info t = clean(type_of(field));
  const std::string count = counter(owner, field);
  if (is_bit_field(field)) {
    const auto width = static_cast<unsigned>(bit_size_of(field));
    return "bits<" + type + ">(\"" + name + "\", [](" + type + "& o) { o." + name + " = static_cast<" + spelled(t) +
           ">(" + util::decimal((1u << width) - 1) + "); }, " + util::decimal(width) + ", " + descriptor(t, "", "0") +
           ")";
  }
  if (is_array_type(t) && !count.empty())
    return "list(\"" + name + "\", " + at + ", sizeof(" + spelled(remove_extent(t)) + "), offsetof(" + type + ", " +
           count + "), sizeof(" + type + "::" + count + "), " + descriptor(remove_extent(t), "", "0") + ")";
  return descriptor(t, name, at);
}

// INFO: The layout of one of ReadingDetail's structs, as a list of how to read each field. Each is made once.
consteval std::string layout(const info s) {
  std::string out = "template <> val layout<" + spelled(s) +
                    ">() {\n  static const val fields = [] {\n    auto fields = val::array();\n";
  for (const info f : fieldsOf(s))
    out += "    fields.call<void>(\"push\", " + fieldDescriptor(s, f) + ");\n";
  return out + "    return fields;\n  }();\n  return fields;\n}\n\n";
}

consteval std::string text() {
  using namespace std::meta;
  const std::vector<info> structs = reachableStructs();
  std::string out =
      "// Generated by codegen's write_bindings target from include/whitaker.hpp's WHITAKER_TAG(bind) tags; do not\n"
      "//  edit. gen stops while this file and those declarations disagree\n"
      "//  (check_bindings).\n"
      "// clang-format off\n\n" +
      names() + labels();
  for (const info s : structs)
    out += "val toJs(const " + spelled(s) + "& value);\n";
  out += "template <typename T> val layout();\n";
  for (const info s : detailStructs())
    out += "template <> val layout<" + spelled(s) + ">();\n";
  out += "\n";
  for (const info s : detailStructs())
    out += layout(s);
  for (const info s : structs) {
    if (isDetailStruct(s)) {
      out += "val toJs(const " + spelled(s) + "& value) { return read(layout<" + spelled(s) + ">(), &value); }\n\n";
      continue;
    }
    out += "val toJs(const " + spelled(s) + "& value) {\n  auto fields = val::object();\n";
    for (const info f : fieldsOf(s))
      out += "  fields.set(\"" + std::string{identifier_of(f)} + "\", " + fieldExpression(s, f) + ");\n";
    out += "  return fields;\n}\n\n";
  }

  out += "EMSCRIPTEN_BINDINGS(whitaker) {\n";
  for (const info c : boundClasses()) {
    const std::string type = spelled(c);
    out += "  class_<" + type + ">(\"" + std::string{identifier_of(c)} + "\")\n      .constructor<>()";
    for (const info f : taggedFunctions(^^whitaker)) {
      if (ownerOf(f) != c)
        continue;
      const std::string name{identifier_of(f)};
      // NOTE: Embind keeps a method const only when its self is a const pointer, so a const handle can call it.
      const bool readOnly = is_const(remove_reference(type_of(parameters_of(f)[0])));
      const std::string self = readOnly ? "const " + type + "* self" : type + "& self";
      const std::string policy = readOnly ? ", emscripten::allow_raw_pointers()" : "";
      for (std::size_t end = requiredCount(f); end <= parameters_of(f).size(); ++end)
        out += "\n      .function(\"" + name + "\", optional_override([](" + self + jsParameters(f, 1, end) + ") { " +
               functionBody(f, "whitaker::" + name + (readOnly ? "(*self" : "(self") + jsArguments(f, 1, end) + ")") +
               " })" + policy + ")";
    }
    out += ";\n\n";
  }
  for (const info f : taggedFunctions(^^whitaker)) {
    if (ownerOf(f) != info{})
      continue;
    const std::string name{identifier_of(f)};
    for (std::size_t end = requiredCount(f); end <= parameters_of(f).size(); ++end) {
      const std::string parameters = jsParameters(f, 0, end), arguments = jsArguments(f, 0, end);
      out += "  function(\"" + name + "\", optional_override([](" +
             (parameters.empty() ? "" : parameters.substr(2)) + ") { " +
             functionBody(f, "whitaker::" + name + "(" + (arguments.empty() ? "" : arguments.substr(2)) + ")") +
             " }));\n";
    }
  }
  return out + "  function(\"label\", &label);\n}\n";
}

constexpr std::string_view kText = std::define_static_string(text());
inline constexpr Output kOutputs[] = {{"bindings/js/whitaker_generated.inc", kText}};

} // namespace bindings::js
