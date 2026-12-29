#pragma once

// INFO: What every binding reads from whitaker.hpp: the functions tagged WHITAKER_TAG(bind), or bindC for C, the
//  structs reached by following their return types, and the fields not tagged WHITAKER_TAG(hide). Each binding's file
//  writes its language.
#include "util/reflect_util.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <meta>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace bindings {

using std::meta::info;

consteval auto unchecked() { return std::meta::access_context::unchecked(); }

// INFO: A file a binding writes: its path from the repository root, and its text.
struct Output {
  const char* path{};
  std::string_view text{};
};

consteval std::vector<info> taggedFunctions(const info scope) {
  std::vector<info> out{};
  for (const info m : std::meta::members_of(scope, unchecked()))
    if (std::meta::is_function(m) && util::tag<whitaker::tag::Bind>(m))
      out.push_back(m);
  return out;
}

consteval info clean(const info type) { return std::meta::dealias(std::meta::remove_cvref(std::meta::dealias(type))); }

consteval bool isOptional(const info t) {
  return std::meta::has_template_arguments(t) && std::meta::template_of(t) == ^^std::optional;
}

// INFO: The classes a binding makes objects of. A binding makes a function that takes one first into its method.
consteval std::vector<info> boundClasses() { return {^^whitaker::Result}; }

consteval bool isBoundClass(const info type) { return std::ranges::contains(boundClasses(), clean(type)); }

// NOTE: string_view has a begin() too, but is text. A field can be called begin as well, as in Piece.
consteval bool isRange(const info t) {
  using namespace std::meta;
  if (!is_class_type(t) || t == dealias(^^std::string_view))
    return false;
  const auto members = members_of(t, unchecked());
  return std::ranges::any_of(members, [](const info m) {
    return has_identifier(m) && identifier_of(m) == "begin" && !is_nonstatic_data_member(m);
  });
}

consteval info rangeValue(const info t) {
  const std::array arguments{t};
  return std::meta::dealias(std::meta::substitute(^^std::ranges::range_value_t, arguments));
}

using util::isTypedNumber;

// INFO: A `const char*`, or a `char` array holding the text itself.
consteval bool isText(const info t) {
  using namespace std::meta;
  return (is_pointer_type(t) && remove_cv(remove_pointer(t)) == ^^char) ||
         (is_array_type(t) && remove_cv(remove_extent(t)) == ^^char);
}

// INFO: Python and JavaScript get the text from a struct with a single text field. C keeps the struct.
consteval bool isWrappedText(const info t) {
  using namespace std::meta;
  if (!is_class_type(t))
    return false;
  const auto fields = nonstatic_data_members_of(t, unchecked());
  return fields.size() == 1 && isText(type_of(fields[0]));
}

consteval std::vector<info> fieldsOf(const info t) {
  std::vector<info> out{};
  for (const info f : std::meta::nonstatic_data_members_of(t, unchecked()))
    if (!util::tag<whitaker::tag::Hide>(f))
      out.push_back(f);
  return out;
}

// INFO: The field beside `field` that counts it (addons, addonCount), or empty when there is none.
consteval std::string counter(const info owner, const info field) {
  using namespace std::meta;
  const std::string name{identifier_of(field)};
  const std::string count = name.substr(0, name.size() - 1) + "Count";
  const auto all = nonstatic_data_members_of(owner, unchecked());
  return std::ranges::any_of(all, [&](const info f) { return identifier_of(f) == count; }) ? count : "";
}

consteval void collect(const info type, std::vector<info>& structs) {
  using namespace std::meta;
  const info t = clean(type);
  if (t == dealias(^^std::string_view) || isText(t))
    return;
  if (is_pointer_type(t))
    return collect(remove_pointer(t), structs);
  if (is_array_type(t))
    return collect(remove_extent(t), structs);
  if (isOptional(t))
    return collect(template_arguments_of(t)[0], structs);
  if (isRange(t))
    return collect(rangeValue(t), structs);
  if (!is_class_type(t) || isTypedNumber(t) || isWrappedText(t) || isBoundClass(t) ||
      std::ranges::find(structs, t) != structs.end())
    return;
  structs.push_back(t);
  for (const info f : fieldsOf(t))
    collect(type_of(f), structs);
}

// INFO: ReadingDetail and the structs it holds.
// NOTE: None of them points into a Result, so a copy outlives it.
consteval std::vector<info> detailStructs() {
  std::vector<info> structs{};
  collect(^^whitaker::ReadingDetail, structs);
  return structs;
}

consteval bool isDetailStruct(const info type) { return std::ranges::contains(detailStructs(), clean(type)); }

consteval std::vector<info> reachableStructs() {
  std::vector<info> structs{};
  for (const info scope : {^^whitaker::Result, ^^whitaker})
    for (const info f : taggedFunctions(scope))
      collect(std::meta::return_type_of(f), structs);
  return structs;
}

// NOTE: Reflection sees through the aliases, to a name that differs between platforms.
consteval std::string spelled(const info type) {
  using namespace std::meta;
  const info t = clean(type);
  if (t == dealias(^^std::size_t))
    return "std::size_t";
  if (t == dealias(^^::uint16_t))
    return "std::uint16_t";
  if (t == dealias(^^::uint8_t))
    return "std::uint8_t";
  if (t == dealias(^^std::string_view))
    return "std::string_view";
  return std::string{display_string_of(t)};
}

// INFO: A handle: an enum with no values, a number with a type of its own (WordIndex). A binding passes its number.
consteval bool isHandle(const info t) { return std::meta::is_enum_type(t) && std::meta::enumerators_of(t).empty(); }

// INFO: The bound class a function takes first, or the null info when it takes none.
consteval info ownerOf(const info function) {
  const auto parameters = std::meta::parameters_of(function);
  return !parameters.empty() && isBoundClass(std::meta::type_of(parameters[0]))
             ? clean(std::meta::type_of(parameters[0]))
             : info{};
}

// INFO: How many parameters a call must pass: those before the trailing ones with a default.
consteval std::size_t requiredCount(const info function) {
  const auto parameters = std::meta::parameters_of(function);
  std::size_t count = parameters.size();
  while (count > 0 && std::meta::has_default_argument(parameters[count - 1]))
    --count;
  return count;
}

// INFO: The name a binding's examples give an object of the class, such as result.
consteval std::string instanceName(const info type) {
  std::string name{std::meta::identifier_of(type)};
  name[0] = static_cast<char>(name[0] - 'A' + 'a');
  return name;
}

// INFO: What each binding writes for a value of a kind coming out to it. In a pattern {e} is the expression, {T} its
//  C++ type, and {inner} the same for what it holds (innerOf).
struct Out {
  char js[128]{};
  char python[128]{};
};

using Column = decltype(&Out::js);

// clang-format off: a table
enum class Kind : std::uint8_t {
  text [[=Out{
      .js     = "text({e})",
      .python = "text({e})"}]],
  view [[=Out{
      .js     = "val(std::string({e}))",
      .python = "py::str({e})"}]],
  array [[=Out{
      .js     = "[&] { auto items = val::array(); for (auto item : {e}) items.call<void>(\"push\", {inner}); "
                "return items; }()",
      .python = "[&] { py::list items; for (auto item : {e}) items.append({inner}); return items; }()"}]],
  flag [[=Out{
      .js     = "val(bool({e}))",
      .python = "py::bool_({e})"}]],
  handle [[=Out{
      .js     = "val(std::to_underlying({e}))",
      .python = "py::int_(std::to_underlying({e}))"}]],
  named [[=Out{
      .js     = "val(enumName(static_cast<{T}>({e})))",
      .python = "enumValue(static_cast<{T}>({e}))"}]],
  number [[=Out{
      .js     = "val(+({e}))",
      .python = "py::int_({e})"}]],
  optional [[=Out{
      .js     = "({e} ? {inner} : val::null())",
      .python = "({e} ? py::object({inner}) : py::object(py::none()))"}]],
  range [[=Out{
      .js     = "[&] { auto items = val::array(); for (auto&& item : {e}) items.call<void>(\"push\", {inner}); "
                "return items; }()",
      .python = "[&] { py::list items; for (auto&& item : {e}) items.append({inner}); return items; }()"}]],
  wrapped [[=Out{
      .js     = "{inner}",
      .python = "{inner}"}]],
  nested [[=Out{
      .js     = "toJs({e})",
      .python = "toPython({e})"}]],
};
// clang-format on

// NOTE: Each check comes before the ones it overlaps. A char array is text, a handle is an enum, and an optional
//  and a string_view have a begin() as a range does.
consteval Kind kindOf(const info type) {
  using namespace std::meta;
  const info t = clean(type);
  if (isText(t))
    return Kind::text;
  if (is_array_type(t))
    return Kind::array;
  if (t == ^^bool)
    return Kind::flag;
  if (isHandle(t))
    return Kind::handle;
  if (is_enum_type(t))
    return Kind::named;
  if (is_arithmetic_type(t))
    return Kind::number;
  if (t == dealias(^^std::string_view))
    return Kind::view;
  if (isOptional(t))
    return Kind::optional;
  if (isRange(t))
    return Kind::range;
  if (isTypedNumber(t) || isWrappedText(t))
    return Kind::wrapped;
  return Kind::nested;
}

struct Inner {
  info type{};
  std::string expression{};
};

consteval Inner innerOf(const info type, const std::string& expression) {
  using namespace std::meta;
  const info t = clean(type);
  switch (kindOf(t)) {
    case Kind::array:
      return {remove_extent(t), "item"};
    case Kind::optional:
      return {template_arguments_of(t)[0], "*" + expression};
    case Kind::range:
      return {rangeValue(t), "item"};
    case Kind::wrapped: {
      const info field = nonstatic_data_members_of(t, unchecked())[0];
      return {type_of(field), expression + "." + std::string{identifier_of(field)}};
    }
    case Kind::text:
    case Kind::view:
    case Kind::flag:
    case Kind::handle:
    case Kind::named:
    case Kind::number:
    case Kind::nested:
      return {t, expression};
  }
  return {t, expression};
}

consteval std::string_view patternOf(const Kind kind, const Column column) {
  for (const info each : std::meta::enumerators_of(^^Kind))
    if (const auto out = util::tag<Out>(each); out && std::meta::extract<Kind>(each) == kind)
      return std::define_static_string(std::string_view{(*out).*column});
  return {};
}

consteval bool complete(const Column column) {
  return std::ranges::none_of(std::meta::enumerators_of(^^Kind), [column](const info each) {
    return patternOf(std::meta::extract<Kind>(each), column).empty();
  });
}

consteval std::string written(const Column column, const info type, const std::string& expression) {
  const std::string_view pattern = patternOf(kindOf(type), column);
  std::string out{};
  for (std::size_t i = 0; i < pattern.size();) {
    if (pattern.substr(i).starts_with("{e}")) {
      out += expression;
      i += 3;
    } else if (pattern.substr(i).starts_with("{T}")) {
      out += spelled(type);
      i += 3;
    } else if (pattern.substr(i).starts_with("{inner}")) {
      const Inner inner = innerOf(type, expression);
      out += written(column, inner.type, inner.expression);
      i += 7;
    } else {
      out += pattern[i++];
    }
  }
  return out;
}

// INFO: Python and JavaScript look up one word at a time, so the word index is always 0 and not a parameter.
consteval bool isWhichWord(const info parameter) {
  return clean(std::meta::type_of(parameter)) == ^^whitaker::WordIndex;
}
inline constexpr std::string_view kFirstWord = "whitaker::WordIndex{0}";

// INFO: The parameters from `first` on, as a binding takes them: a handle as its number.
consteval std::string parameterList(const info function, const std::size_t first = 0) {
  using namespace std::meta;
  std::string out{};
  const auto parameters = parameters_of(function);
  for (std::size_t i = first; i < parameters.size(); ++i) {
    if (isWhichWord(parameters[i]))
      continue;
    const info t = clean(type_of(parameters[i]));
    out += (out.empty() ? "" : ", ") + spelled(isHandle(t) ? underlying_type(t) : t) + " " +
           std::string{identifier_of(parameters[i])};
  }
  return out;
}

// INFO: The same parameters passed on to the C++ call: a handle made back from its number.
consteval std::string argumentList(const info function, const std::size_t first = 0) {
  using namespace std::meta;
  std::string out{};
  const auto parameters = parameters_of(function);
  for (std::size_t i = first; i < parameters.size(); ++i) {
    const info t = clean(type_of(parameters[i]));
    const std::string name{identifier_of(parameters[i])};
    out += (out.empty() ? "" : ", ") + (isWhichWord(parameters[i]) ? std::string{kFirstWord}
                                        : isHandle(t)              ? "static_cast<" + spelled(t) + ">(" + name + ")"
                                                                   : name);
  }
  return out;
}

} // namespace bindings
