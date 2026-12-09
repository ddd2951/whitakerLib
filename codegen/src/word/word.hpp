#pragma once

#include "source/source.hpp"
#include "word/entries.hpp"

#include <cstdint>
#include <meta>
#include <type_traits>

namespace word {

template <std::meta::info file> struct Row {
  std::uint32_t value{};
  friend constexpr bool operator==(Row, Row) = default;
};

using DictlineRow = Row<^^source::scheme::dictline>;
using InflectsRow = Row<^^source::scheme::inflects>;
using UniquesRow = Row<^^source::scheme::uniques>;
static_assert(std::is_trivially_copyable_v<DictlineRow>);
static_assert(std::is_trivially_copyable_v<InflectsRow>);
static_assert(std::is_trivially_copyable_v<UniquesRow>);

inline constexpr DictlineRow kEsse{source::scheme::dictline::kEntriesPerFile};
inline constexpr InflectsRow kAdverbPositive{source::scheme::inflects::kEntriesPerFile};
inline constexpr InflectsRow kAdverbSuperlative{kAdverbPositive.value + 1};

inline constexpr std::uint32_t kDictlineWords{kEsse.value + 1};
// INFO: UNIQUES' words are numbered after DICTLINE's.
inline constexpr std::uint32_t kUniqueBase{kDictlineWords};
inline constexpr std::uint32_t kInflectsWords{kAdverbSuperlative.value + 1};

[[nodiscard]] const DictlineEntry& entry(DictlineRow row);
[[nodiscard]] const InflectsEntry& entry(InflectsRow row);
[[nodiscard]] const UniquesEntry& entry(UniquesRow row);
[[nodiscard]] const AddonsEntry& entry(source::AddonsIndex row);

} // namespace word
