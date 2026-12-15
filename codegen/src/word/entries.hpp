#pragma once

#include "latin.hpp"
#include "types/grammar.hpp"
#include "types/source_types.hpp"
#include "util/reflect_util.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <optional>
#include <string_view>
#include <type_traits>

// INFO: The records gen reads. Their annotations give each file's layout.
namespace word {

using Stem = std::optional<std::string_view>;
inline constexpr std::string_view kMissingStem{"zzz"};

struct Column {
  std::size_t at{};
  std::size_t width{};
};
static_assert(std::is_trivially_copyable_v<Column>);

struct PartColumn {
  std::size_t at{};
  std::size_t width{};
};
static_assert(std::is_trivially_copyable_v<PartColumn>);

struct OnLine {
  std::size_t line{};
};
static_assert(std::is_trivially_copyable_v<OnLine>);

struct PresentIf {
  const char* member{};
  consteval PresentIf(const char* name) : member{std::define_static_string(std::string_view{name})} {}
};
static_assert(std::is_trivially_copyable_v<PresentIf>);

template <typename R> consteval std::size_t linesOf() {
  std::size_t lines{1};
  for (const std::meta::info member : util::kMembers<R>)
    if (const std::optional<OnLine> onLine = util::tag<OnLine>(member))
      lines = std::max(lines, onLine->line + 1);
  return lines;
}

struct Labels {
  [[= Column{1, 1}]] latin::Age age{};
  [[= Column{3, 1}]] latin::Area area{};
  [[= Column{5, 1}]] latin::Geography geography{};
  [[= Column{7, 1}]] latin::Frequency frequency{};
  [[= Column{9, 1}]] latin::Source source{};
};
static_assert(std::is_trivially_copyable_v<Labels>);

struct [[= source::From<source::Whitaker>{"data/source/DICTLINE.GEN", source::SourceKind::foundation,
                                          source::SourceInputKind::lines}]] DictlineEntry {
  [[= Column{0, 19}]] Stem stem1{};
  [[= Column{19, 19}]] Stem stem2{};
  [[= Column{38, 19}]] Stem stem3{};
  [[= Column{57, 19}]] Stem stem4{};
  [[ = Column{83, 16}, = PartColumn{76, 7} ]] latin::Entry grammar{};
  [[= Column{99, 11}]] Labels labels{};
  [[= Column{110, 0}]] std::string_view senses{};
  std::string_view packon{};
};
static_assert(std::is_trivially_copyable_v<DictlineEntry>);

struct [[= source::From<source::Whitaker>{"data/source/INFLECTS.LAT", source::SourceKind::foundation,
                                          source::SourceInputKind::lines}]] InflectsEntry {
  latin::Inflection grammar{};
  latin::StemKey stemKey{};
  latin::CharacterCount characterCount{};
  [[= PresentIf{"characterCount"}]] std::string_view ending{};
  latin::Age age{};
  latin::Frequency frequency{};
};
static_assert(std::is_trivially_copyable_v<InflectsEntry>);

struct [[= source::From<source::Whitaker>{"data/source/UNIQUES.LAT", source::SourceKind::foundation,
                                          source::SourceInputKind::lines}]] UniquesEntry {
  [[= OnLine{0}]] std::string_view form{};
  [[= OnLine{1}]] latin::Inflection inflection{};
  [[= OnLine{1}]] latin::Entry grammar{};
  [[= OnLine{1}]] Labels labels{};
  [[= OnLine{2}]] std::string_view senses{};
};
static_assert(std::is_trivially_copyable_v<UniquesEntry>);

struct [[= source::From<source::Whitaker>{"data/source/ADDONS.LAT", source::SourceKind::foundation,
                                          source::SourceInputKind::lines}]] AddonsEntry {
  latin::Addon addon{};
  [[= OnLine{2}]] std::string_view meaning{};
  latin::AddonKind kind{};
};
static_assert(std::is_trivially_copyable_v<AddonsEntry>);

template <typename R> struct Row {
  std::uint32_t value{};
  friend constexpr bool operator==(Row, Row) = default;
};

using DictlineRow = Row<DictlineEntry>;
using InflectsRow = Row<InflectsEntry>;
using UniquesRow = Row<UniquesEntry>;
using AddonsRow = Row<AddonsEntry>;
static_assert(std::is_trivially_copyable_v<DictlineRow>);

} // namespace word
