#pragma once

// INFO: The texts of bindings/c/whitaker.h and bindings/c/whitaker_c.inc: a C binding of what whitaker.hpp tags
//  WHITAKER_TAG(bind) (reflect.hpp). Structs are C mirrors of the C++ ones, held to their layout by the asserts the
//  .inc writes, so a value crosses as its bytes. A function returning a range has no C form: C reads by index.
#include "bindings/reflect.hpp"
#include "util/reflect_util.hpp"

#include <algorithm>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace bindings::c {

// INFO: NounKind -> NOUN_KIND; readingCount -> reading_count.
consteval std::string snake(std::string_view name, bool upper) {
  std::string out;
  char before = '_';
  for (const char c : name) {
    const bool capital = c >= 'A' && c <= 'Z';
    if (capital && ((before >= 'a' && before <= 'z') || (before >= '0' && before <= '9')))
      out += '_';
    before = c;
    out += static_cast<char>(upper ? (c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c) : (capital ? c - 'A' + 'a' : c));
  }
  return out;
}

consteval std::string structName(info t) { return "Whitaker" + std::string{std::meta::identifier_of(t)}; }

// NOTE: An optional has a begin() too, but comes back through a pointer.
consteval bool hasC(info function) {
  const info t = clean(std::meta::return_type_of(function));
  return !isRange(t) || isOptional(t);
}

consteval std::vector<info> cFunctions() {
  std::vector<info> out;
  for (const info f : taggedFunctions(^^whitaker))
    if (hasC(f))
      out.push_back(f);
  return out;
}

// INFO: Every struct a C function hands out, each after the structs its fields hold.
consteval void collectAfterFields(info type, std::vector<info>& structs) {
  using namespace std::meta;
  const info t = clean(type);
  if (is_array_type(t))
    return collectAfterFields(remove_extent(t), structs);
  if (isOptional(t))
    return collectAfterFields(template_arguments_of(t)[0], structs);
  if (!is_class_type(t) || isTypedNumber(t) || t == dealias(^^std::string_view) ||
      std::ranges::find(structs, t) != structs.end())
    return;
  for (const info f : fieldsOf(t))
    collectAfterFields(type_of(f), structs);
  structs.push_back(t);
}

consteval std::vector<info> cStructs() {
  std::vector<info> structs;
  for (const info f : cFunctions())
    collectAfterFields(std::meta::return_type_of(f), structs);
  return structs;
}

// INFO: A number's C type, by its size and sign.
consteval std::string number(info t) {
  using namespace std::meta;
  const info u = is_enum_type(t) ? underlying_type(t) : t;
  if (dealias(u) == dealias(^^std::size_t))
    return "size_t";
  const std::size_t bits = size_of(u) * 8;
  return (is_signed_type(u) ? "int" : "uint") + util::decimal(static_cast<unsigned>(bits)) + "_t";
}

consteval std::string fieldType(info type) {
  using namespace std::meta;
  const info t = clean(type);
  if (t == ^^bool)
    return "bool";
  if (t == ^^char)
    return "char";
  if (isText(t) && is_pointer_type(t))
    return "const char*";
  if (isTypedNumber(t))
    return number(type_of(nonstatic_data_members_of(t, unchecked())[0]));
  if (is_class_type(t))
    return structName(t);
  return number(t);
}

consteval std::string field(info member) {
  using namespace std::meta;
  const std::string name{identifier_of(member)};
  const info t = clean(type_of(member));
  if (is_bit_field(member))
    return fieldType(t) + " " + name + " : " + util::decimal(static_cast<unsigned>(bit_size_of(member)));
  if (is_array_type(t))
    return fieldType(remove_extent(t)) + " " + name + "[" + util::decimal(static_cast<unsigned>(extent(t))) + "]";
  return fieldType(t) + " " + name;
}

consteval std::string parameter(info p) {
  using namespace std::meta;
  const std::string name{identifier_of(p)};
  const info t = clean(type_of(p));
  if (isBoundClass(t))
    return std::string{is_const(remove_reference(type_of(p))) ? "const " : ""} + structName(t) + "* " + name;
  if (t == dealias(^^std::string_view))
    return "const char* " + name + ", size_t " + name + "Size";
  if (is_enum_type(t) && !isHandle(t))
    return "Whitaker" + std::string{identifier_of(t)} + " " + name;
  return fieldType(t) + " " + name;
}

// INFO: The C name of a tagged call. A call on any class but Result carries the class name, as in
//  whitaker_sentence_clear.
consteval std::string cName(info f) {
  const info owner = ownerOf(f);
  const bool prefixed = owner != info{} && owner != ^^whitaker::Result;
  return "whitaker_" + (prefixed ? snake(std::meta::identifier_of(owner), false) + "_" : std::string{}) +
         snake(std::meta::identifier_of(f), false);
}

// INFO: A tagged call as C spells it. A function returning a range has none. An optional comes back through a pointer
//  named after the call, and the call returns whether there was one.
consteval std::string call(info f) {
  using namespace std::meta;
  if (!hasC(f))
    return "(none: C reads by index)";
  std::string list;
  for (const info p : parameters_of(f)) {
    const std::string name{identifier_of(p)};
    list += (list.empty() ? "" : ", ") + name +
            (clean(type_of(p)) == dealias(^^std::string_view) ? ", " + name + "Size" : "");
  }
  if (isOptional(clean(return_type_of(f))))
    list += ", &" + std::string{identifier_of(f)};
  return cName(f) + "(" + list + ")";
}

consteval std::string argument(info p) {
  using namespace std::meta;
  const std::string name{identifier_of(p)};
  const info t = clean(type_of(p));
  if (isBoundClass(t))
    return "*reinterpret_cast<" + std::string{is_const(remove_reference(type_of(p))) ? "const " : ""} + spelled(t) +
           "*>(" + name + ")";
  if (t == dealias(^^std::string_view))
    return "std::string_view{" + name + ", " + name + "Size}";
  if (is_enum_type(t) || isTypedNumber(t))
    return "static_cast<" + spelled(t) + ">(" + name + ")";
  return name;
}

consteval std::string returnType(info function) {
  using namespace std::meta;
  const info t = clean(return_type_of(function));
  if (t == ^^void)
    return "void";
  if (isOptional(t))
    return "bool";
  if (t == dealias(^^std::string_view))
    return "WhitakerText";
  if (is_enum_type(t) && !isHandle(t))
    return "Whitaker" + std::string{identifier_of(t)};
  return fieldType(t);
}

consteval std::string returned(info function, const std::string& call) {
  using namespace std::meta;
  const info t = clean(return_type_of(function));
  if (t == ^^void)
    return call + ";";
  if (isOptional(t))
    return "const auto value = " + call + ";\n  if (value)\n    *" + std::string{identifier_of(function)} +
           " = std::bit_cast<" + fieldType(template_arguments_of(t)[0]) + ">(*value);\n  return value.has_value();";
  if (t == dealias(^^std::string_view))
    return "const std::string_view text = " + call + ";\n  return {text.data(), text.size()};";
  if (is_class_type(t))
    return "return std::bit_cast<" + structName(t) + ">(" + call + ");";
  if (is_enum_type(t))
    return "return static_cast<" + returnType(function) + ">(" + call + ");";
  return "return " + call + ";";
}

consteval std::string signature(info function) {
  using namespace std::meta;
  std::string list;
  for (const info p : parameters_of(function))
    list += (list.empty() ? "" : ", ") + parameter(p);
  const info t = clean(return_type_of(function));
  if (isOptional(t))
    list += ", " + fieldType(template_arguments_of(t)[0]) + "* " + std::string{identifier_of(function)};
  return returnType(function) + " " + cName(function) + "(" + (list.empty() ? "void" : list) + ")";
}

// NOTE: A value is spelled in C's upper case unless that would merge two values of its type, as NounKind's WORDS
//  tokens P and p would; such a type keeps its C++ spellings.
consteval bool upperCaseIsDistinct(info type) {
  std::vector<std::string> names{};
  for (const info e : std::meta::enumerators_of(type))
    names.push_back(snake(std::meta::identifier_of(e), true));
  std::ranges::sort(names);
  return std::ranges::adjacent_find(names) == names.end();
}

// INFO: Each enumerator of `type` as the C binding spells it, in order: WHITAKER_ADDON_KIND_TICKON.
// NOTE: One list per type, not one call per enumerator: upperCaseIsDistinct reads every enumerator.
consteval std::vector<std::string> enumeratorNames(info type) {
  using namespace std::meta;
  const bool distinct = upperCaseIsDistinct(type);
  const std::string prefix = "WHITAKER_" + snake(identifier_of(type), true) + "_";
  std::vector<std::string> out{};
  for (const info e : enumerators_of(type))
    out.push_back(prefix + (distinct ? snake(identifier_of(e), true) : std::string{identifier_of(e)}));
  return out;
}

// INFO: Every enum of latin and whitaker the C binding writes; handles are not enums to C.
consteval std::vector<info> cEnums() {
  using namespace std::meta;
  std::vector<info> out{};
  for (const info scope : {^^latin, ^^whitaker})
    for (const info e : members_of(scope, unchecked()))
      if (is_type(e) && is_enum_type(e) && has_identifier(e) && !isHandle(e))
        out.push_back(e);
  return out;
}

consteval std::string enumeration(info type) {
  using namespace std::meta;
  std::string out = "typedef enum Whitaker" + std::string{identifier_of(type)} + " {\n";
  const auto enumerators = enumerators_of(type);
  const std::vector<std::string> names = enumeratorNames(type);
  for (std::size_t i = 0; i < enumerators.size(); ++i)
    out += "  " + names[i] + " = " + util::decimal(static_cast<unsigned>(util::valueOf(enumerators[i]))) + ",\n";
  return out + "} Whitaker" + std::string{identifier_of(type)} + ";\n\n";
}

// INFO: The label call of an enum a reader sees: whitaker_case_label, NULL for a value not in the enum.
consteval std::string labelSignature(info type) {
  return "const char* whitaker_" + snake(std::meta::identifier_of(type), false) + "_label(" + structName(type) +
         " value)";
}

// INFO: The calls that make and free an object of a bound class, such as whitaker_result_new and whitaker_result_free.
struct ClassSignatures {
  std::string made{};
  std::string freed{};
};

consteval ClassSignatures classSignatures(info c) {
  const std::string type = structName(c), name = instanceName(c), snaked = snake(std::meta::identifier_of(c), false);
  return {type + "* whitaker_" + snaked + "_new(void)",
          "void whitaker_" + snaked + "_free(" + type + "* " + name + ")"};
}

consteval std::string header() {
  using namespace std::meta;
  std::string out =
      "// Generated by codegen's write_bindings target from include/whitaker.hpp's WHITAKER_TAG(bind) tags; do not\n"
      "//  edit. gen stops while this file and those declarations disagree\n"
      "//  (check_bindings).\n"
      "// INFO: The C binding of whitaker.hpp, with the same calls and fields under the same names. The promises at\n"
      "//  the top of whitaker.hpp hold here too. Make each object with its _new call, such as whitaker_result_new or\n"
      "//  whitaker_sentence_new, and give it back with its _free call. A NULL object is not allowed.\n"
      "// clang-format off\n"
      "#ifndef WHITAKER_H\n#define WHITAKER_H\n\n"
      "#include <stdbool.h>\n#include <stddef.h>\n#include <stdint.h>\n\n"
      "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
  out += "#define WHITAKER_VERSION \"" + std::string{whitaker::kVersion} + "\"\n";
  out += "#define WHITAKER_MAX_WORD_LENGTH " + util::decimal(static_cast<unsigned>(whitaker::kMaxWordLength)) + "\n";
  out += "#define WHITAKER_FIRST_UNIQUE " + util::decimal(std::to_underlying(whitaker::kFirstUnique)) + "\n";
  out +=
      "#define WHITAKER_NO_DICTIONARY_WORD " + util::decimal(std::to_underlying(whitaker::kNoDictionaryWord)) + "\n\n";
  for (const info e : cEnums())
    out += enumeration(e);
  for (const info c : boundClasses())
    out += "typedef struct " + structName(c) + " " + structName(c) + ";\n";
  out += "\n";
  out += "typedef struct WhitakerText {\n  const char* data;\n  size_t size;\n} WhitakerText;\n\n";
  for (const info s : cStructs()) {
    out += "typedef struct " + structName(s) + " {\n";
    for (const info f : fieldsOf(s))
      out += "  " + field(f) + ";\n";
    out += "} " + structName(s) + ";\n\n";
  }
  for (const info c : boundClasses()) {
    const auto [made, freed] = classSignatures(c);
    out += made + ";\n" + freed + ";\n";
  }
  for (const info f : cFunctions())
    out += signature(f) + ";\n";
  for (const info e : cEnums())
    if (util::isReaderFacing(e))
      out += labelSignature(e) + ";\n";
  return out + "\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
}

consteval std::string wrappers() {
  using namespace std::meta;
  std::string out = "// Generated by codegen's write_bindings target with whitaker.h; do not edit.\n"
                    "// clang-format off\n\n";
  for (const info s : cStructs()) {
    const std::string c = structName(s), cpp = spelled(s);
    out += "static_assert(sizeof(" + c + ") == sizeof(" + cpp + ") && alignof(" + c + ") == alignof(" + cpp + "));\n";
    for (const info f : fieldsOf(s))
      if (!is_bit_field(f))
        out += "static_assert(offsetof(" + c + ", " + std::string{identifier_of(f)} + ") == offsetof(" + cpp + ", " +
               std::string{identifier_of(f)} + "));\n";
  }
  out += "\n";
  for (const info c : boundClasses()) {
    const auto [made, freed] = classSignatures(c);
    out += "extern \"C\" " + made + " {\n  return reinterpret_cast<" + structName(c) + "*>(new (std::nothrow) " +
           spelled(c) + "{});\n}\n\n";
    out +=
        "extern \"C\" " + freed + " {\n  delete reinterpret_cast<" + spelled(c) + "*>(" + instanceName(c) + ");\n}\n\n";
  }
  for (const info f : cFunctions()) {
    std::string arguments;
    for (const info p : parameters_of(f))
      arguments += (arguments.empty() ? "" : ", ") + argument(p);
    out += "extern \"C\" " + signature(f) + " {\n  " +
           returned(f, "whitaker::" + std::string{identifier_of(f)} + "(" + arguments + ")") + "\n}\n\n";
  }
  for (const info e : cEnums())
    if (util::isReaderFacing(e))
      out += "extern \"C\" " + labelSignature(e) + " {\n  return latin::label(static_cast<" + spelled(e) +
             ">(value));\n}\n\n";
  return out;
}

constexpr std::string_view kHeader = std::define_static_string(header());
constexpr std::string_view kWrappers = std::define_static_string(wrappers());
inline constexpr Output kOutputs[] = {{"bindings/c/whitaker.h", kHeader}, {"bindings/c/whitaker_c.inc", kWrappers}};

} // namespace bindings::c
