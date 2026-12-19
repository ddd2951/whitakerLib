#pragma once

#include "src/search/relationship_schema.hpp"
#include "util/reflect_util.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <format>
#include <iterator>
#include <meta>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace util::cpp {

template <typename T> consteval std::string typeName() {
  using namespace std::meta;
  if constexpr (std::is_same_v<T, std::uint8_t>)
    return "std::uint8_t";
  else if constexpr (std::is_same_v<T, std::uint16_t>)
    return "std::uint16_t";
  else if constexpr (std::is_same_v<T, std::uint32_t>)
    return "std::uint32_t";
  else if constexpr (std::is_same_v<T, std::uint64_t>)
    return "std::uint64_t";
  else if constexpr (whitaker::relationship::IsArray<T>::value)
    return "std::array<" + typeName<typename T::value_type>() + ", " + util::decimal(std::tuple_size_v<T>) + ">";
  else {
    // NOTE: The header is inside whitaker, so drop that prefix. Gen-defined structs are declared locally.
    auto name = display_string_of(^^T);
    if (name.starts_with("whitaker::"))
      name.remove_prefix(std::string_view{"whitaker::"}.size());
    else if (is_class_type(^^T))
      return std::string{identifier_of(^^T)};
    return std::string{name};
  }
}

template <typename T> inline constexpr auto kTypeName = std::define_static_string(typeName<T>());

template <typename T> void definition(std::string& out) {
  constexpr auto name = std::meta::identifier_of(^^T);
  std::format_to(std::back_inserter(out), "struct {} {{\n", name);
  // clang-format off
  template for (constexpr auto field : util::kMembers<T>) {
    using Field = [:std::meta::type_of(field):];
    std::format_to(std::back_inserter(out), "  {} {}{{}};\n", kTypeName<Field>, std::meta::identifier_of(field));
  }
  // clang-format on
  std::format_to(std::back_inserter(out), "}};\nstatic_assert(std::is_trivially_copyable_v<{}>);\n\n", name);
}

template <typename T> void value(std::string& out, const T& v) {
  if constexpr (std::is_enum_v<T>) {
    std::string name{};
    template for (constexpr auto e : util::kEnumerators<T>) if ([:e:] == v) name = std::meta::identifier_of(e);
    if (name.empty())
      std::format_to(std::back_inserter(out), "{}{{{}}}", kTypeName<T>, +std::to_underlying(v));
    else
      std::format_to(std::back_inserter(out), "{}::{}", kTypeName<T>, name);
  } else if constexpr (std::is_integral_v<T>) {
    out += std::to_string(+v);
    if constexpr (std::is_same_v<T, std::uint64_t>)
      out += "ull";
  } else if constexpr (whitaker::relationship::IsArray<T>::value) {
    out += '{';
    bool first = true;
    for (const auto& item : v) {
      if (!first)
        out += ", ";
      first = false;
      value(out, item);
    }
    out += '}';
  } else {
    static_assert(std::is_aggregate_v<T> && std::is_trivially_copyable_v<T>);
    out += '{';
    bool first = true;
    // clang-format off
    template for (constexpr auto field : util::kMembers<T>) {
      std::string entry = std::format(".{} = ", std::meta::identifier_of(field));
      value(entry, v.[:field:]);
      if (!first) {
        out += ',';
        const auto newline = out.rfind('\n');
        const auto column = newline == std::string::npos ? out.size() : out.size() - newline - 1;
        out += column + entry.size() + 3 > 120 ? "\n   " : " ";
      }
      first = false;
      out += entry;
    }
    // clang-format on
    out += '}';
  }
}

template <typename Items> void array(std::string& out, const std::string_view name, const Items& items) {
  using T = typename Items::value_type;
  std::format_to(std::back_inserter(out), "inline constexpr std::array<{}, {}> {}{{{{\n", kTypeName<T>, items.size(),
                 name);
  for (const auto& item : items) {
    out += "  ";
    value(out, item);
    out += ",\n";
  }
  out += "}};\n\n";
}

// NOTE: The generated string literal supplies the pool's final NUL.
inline void textPool(std::string& out, const std::string_view name, const std::string_view text) {
  assert(!text.empty() && text.back() == '\0');
  std::format_to(std::back_inserter(out), "inline constexpr char {}[] =\n  \"", name);
  for (const char c : text.substr(0, text.size() - 1)) {
    const auto byte = static_cast<unsigned char>(c);
    if (c == 0) {
      out += "\\000\"\n  \"";
    } else if (byte < ' ' || byte > '~') {
      std::format_to(std::back_inserter(out), "\\{:03o}", byte);
    } else {
      if (c == '"' || c == '\\')
        out += '\\';
      out += c;
    }
  }
  out += "\";\n\n";
}

} // namespace util::cpp
