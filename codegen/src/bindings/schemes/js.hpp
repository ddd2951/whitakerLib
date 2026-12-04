#pragma once

// INFO: The text of bindings/js/whitaker_generated.inc: a JavaScript binding of what whitaker.hpp tags
//  WHITAKER_TAG(bind). JavaScript gets copies (a struct as a plain object, an enum as its name), so nothing it holds
//  can go stale.
#include "bindings/reflect.hpp"
#include "bindings/schemes/c.hpp"
#include "util/reflect_util.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace bindings::js {

consteval std::string toJs(const info type, const std::string& expression) {
  using namespace std::meta;
  const info t = clean(type);
  if (isText(t))
    return "text(" + expression + ")";
  if (is_array_type(t))
    return "[&] { auto items = val::array(); for (auto item : " + expression + ") items.call<void>(\"push\", " +
           toJs(remove_extent(t), "item") + "); return items; }()";
  if (t == ^^bool)
    return "val(bool(" + expression + "))";
  if (isHandle(t))
    return "val(std::to_underlying(" + expression + "))";
  if (is_enum_type(t))
    return "val(enumName(static_cast<" + spelled(t) + ">(" + expression + ")))";
  if (is_arithmetic_type(t))
    return "val(+(" + expression + "))";
  if (t == dealias(^^std::string_view))
    return "val(std::string(" + expression + "))";
  if (isOptional(t))
    return "(" + expression + " ? " + toJs(template_arguments_of(t)[0], "*" + expression) + " : val::null())";
  if (isRange(t))
    return "[&] { auto items = val::array(); for (auto&& item : " + expression + ") items.call<void>(\"push\", " +
           toJs(rangeValue(t), "item") + "); return items; }()";
  if (isTypedNumber(t))
    return toJs(type_of(nonstatic_data_members_of(t, unchecked())[0]), expression + ".value");
  return "toJs(" + expression + ")";
}

consteval std::string counter(const info owner, const info field) {
  using namespace std::meta;
  const std::string name{identifier_of(field)};
  const std::string count = name.substr(0, name.size() - 1) + "Count";
  const auto all = nonstatic_data_members_of(owner, unchecked());
  return std::ranges::any_of(all, [&](const info f) { return identifier_of(f) == count; }) ? count : "";
}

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

consteval std::string jsParameters(const info function, const std::size_t first = 0) {
  using namespace std::meta;
  std::string out{};
  const auto parameters = parameters_of(function);
  for (std::size_t i = first; i < parameters.size(); ++i) {
    const info t = clean(type_of(parameters[i]));
    const std::string type =
        t == dealias(^^std::string_view) ? "const std::string&" : spelled(isHandle(t) ? underlying_type(t) : t);
    out += ", " + type + " " + std::string{identifier_of(parameters[i])};
  }
  return out;
}

consteval std::string call(const info function) {
  using namespace std::meta;
  const auto parameters = parameters_of(function);
  const std::size_t first = readsResult(function) ? 1 : 0;
  std::string list;
  for (std::size_t i = first; i < parameters.size(); ++i)
    list += (list.empty() ? "" : ", ") + std::string{identifier_of(parameters[i])};
  return std::string{readsResult(function) ? "result." : "whitakerLib."} + std::string{identifier_of(function)} + "(" +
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
    out += "[[nodiscard]] constexpr const char* enumName(const " + qualified + " value) {\n  switch (value) {\n";
    for (const info e : enumerators_of(type))
      out += "  case " + qualified + "::" + std::string{identifier_of(e)} + ": return \"" +
             std::string{identifier_of(e)} + "\";\n";
    out += "  }\n  return \"?\";\n}\n\n";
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

consteval std::string text() {
  using namespace std::meta;
  const std::vector<info> structs = reachableStructs();
  std::string out =
      "// Generated by codegen's `bindings` target from include/whitaker.hpp's WHITAKER_TAG(bind) tags; do not\n"
      "//  edit. gen stops while this file and those declarations disagree\n"
      "//  (check_bindings).\n"
      "// clang-format off\n\n" +
      names() + labels();
  for (const info s : structs)
    out += "val toJs(const " + spelled(s) + "& value);\n";
  out += "\n";
  for (const info s : structs) {
    out += "val toJs(const " + spelled(s) + "& value) {\n  auto fields = val::object();\n";
    for (const info f : fieldsOf(s))
      out += "  fields.set(\"" + std::string{identifier_of(f)} + "\", " + fieldExpression(s, f) + ");\n";
    out += "  return fields;\n}\n\n";
  }

  out += "EMSCRIPTEN_BINDINGS(whitaker) {\n  class_<whitaker::Result>(\"Result\")\n      .constructor<>()";
  for (const info f : taggedFunctions(^^whitaker)) {
    if (!readsResult(f))
      continue;
    const std::string name{identifier_of(f)};
    const std::string arguments = argumentList(f, 1);
    out += "\n      .function(\"" + name + "\", optional_override([](whitaker::Result& self" + jsParameters(f, 1) +
           ") { " + functionBody(f, "whitaker::" + name + "(self" + (arguments.empty() ? "" : ", " + arguments) + ")") +
           " }))";
  }
  out += ";\n\n";
  for (const info f : taggedFunctions(^^whitaker)) {
    if (readsResult(f))
      continue;
    const std::string name{identifier_of(f)};
    const std::string parameters = jsParameters(f);
    out += "  function(\"" + name + "\", optional_override([](" + (parameters.empty() ? "" : parameters.substr(2)) +
           ") { " + functionBody(f, "whitaker::" + name + "(" + argumentList(f) + ")") + " }));\n";
  }
  return out + "  function(\"label\", &label);\n}\n";
}

constexpr std::string_view kText = std::define_static_string(text());
inline constexpr Output kOutputs[] = {{"bindings/js/whitaker_generated.inc", kText}};

} // namespace bindings::js
