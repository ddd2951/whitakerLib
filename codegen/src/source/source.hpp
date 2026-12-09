#pragma once

#include <array>
#include <cstddef>
#include <meta>
#include <string_view>
#include <type_traits>

#include "source/schemes.hpp"

namespace source {

template <std::meta::info file> struct Index {
  std::size_t value{};
  friend constexpr bool operator==(Index, Index) = default;
};

using DictlineIndex = Index<^^scheme::dictline>;
using InflectsIndex = Index<^^scheme::inflects>;
using UniquesIndex = Index<^^scheme::uniques>;
using AddonsIndex = Index<^^scheme::addons>;
static_assert(std::is_trivially_copyable_v<DictlineIndex>);

// clang-format off
template <std::meta::info file> using Lines = std::array<std::string_view, [:file:] ::kLinesPerEntry>;
// clang-format on
using UniquesLines = Lines<^^scheme::uniques>;
using AddonsLines = Lines<^^scheme::addons>;

std::string_view dictline(DictlineIndex entry);
std::string_view inflects(InflectsIndex entry);
UniquesLines uniques(UniquesIndex entry);
AddonsLines addons(AddonsIndex entry);

std::size_t lineNumber(DictlineIndex entry);
std::size_t lineNumber(InflectsIndex entry);
std::size_t lineNumber(UniquesIndex entry);
std::size_t lineNumber(AddonsIndex entry);

} // namespace source
