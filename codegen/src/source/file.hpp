#pragma once

#include "error/error.hpp"
#include "types/source_types.hpp"

#include <cstddef>
#include <meta>
#include <string_view>

namespace source {

template <typename R> consteval std::meta::info fromTag() {
  std::meta::info tag{};
  for (const std::meta::info found : std::meta::annotations_of(^^R)) {
    const std::meta::info type = std::meta::type_of(found);
    if (!std::meta::has_template_arguments(type) || std::meta::template_of(type) != ^^From)
      continue;
    if (tag != std::meta::info{})
      error::fatal("a record type with more than one From tag");
    tag = found;
  }
  if (tag == std::meta::info{})
    error::fatal("a record type without a From tag");
  return tag;
}

template <typename S> consteval bool isCredited() {
  return std::meta::annotations_of_with_type(^^S, ^^Credit).size() == 1;
}

// clang-format off
template <typename R> using SourceOf = [:std::meta::template_arguments_of(std::meta::type_of(fromTag<R>()))[0]:];
// clang-format on

template <typename R> consteval From<SourceOf<R>> fromOf() {
  return std::meta::extract<From<SourceOf<R>>>(fromTag<R>());
}

template <typename R> consteval std::string_view pathOf() { return fromOf<R>().path; }

// NOTE: ADDONS meanings can contain `--`, so only whole-line comments are skipped.
constexpr bool isRecord(std::string_view line) {
  if (line.ends_with('\r'))
    line.remove_suffix(1);
  const std::size_t content = line.find_first_not_of(" \t");
  return content != std::string_view::npos && !line.substr(content).starts_with("--");
}

} // namespace source
