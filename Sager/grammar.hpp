#pragma once

#include <whitaker.hpp>

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

// INFO: Named after who inspired it.
namespace Sager {

static_assert(latin::packed::kGrammarMaximum < 16);

template <typename Value>
concept GrammarValue = (std::is_enum_v<Value> && std::same_as<std::underlying_type_t<Value>, unsigned char>) ||
                       requires(const Value value) {
                         { value.value } -> std::same_as<const unsigned char&>;
                       };

template <GrammarValue Value> constexpr std::uint16_t bitOf(const Value value) {
  if constexpr (std::is_enum_v<Value>)
    return std::uint16_t(1u << std::to_underlying(value));
  else
    return std::uint16_t(1u << value.value);
}

// NOTE: any is the first value of every field.
inline constexpr std::uint16_t kAny = bitOf(latin::Gender::any);

} // namespace Sager

#include "generated/fields_generated.inc"

namespace Sager {

// INFO: For each Field one bit per value, either what a reading is or what is ruled out.
using Columns = std::array<std::uint16_t, std::to_underlying(Field::count)>;

template <GrammarValue Value>
constexpr std::uint16_t bitsOf(const Value first, const std::same_as<Value> auto... rest) {
  return std::uint16_t((bitOf(first) | ... | bitOf(rest)));
}

constexpr bool isPossible(const Columns& ruledOut, const Columns& reading) {
  std::uint16_t clashes = 0;
  for (std::size_t each = 0; each < reading.size(); ++each)
    clashes |= std::uint16_t(ruledOut[each] & reading[each]);
  return clashes == 0;
}

struct Requirement {
  std::uint16_t same{};
  friend bool operator==(const Requirement&, const Requirement&) = default;
};
static_assert(std::to_underlying(Field::count) <= 16);

inline constexpr std::uint16_t kFields = std::uint16_t((1u << std::to_underlying(Field::count)) - 1);

inline constexpr std::uint16_t kSameClause = 1u << 15;
static_assert((kSameClause & kFields) == 0);

constexpr std::uint16_t agreeingValues(const Columns& reading, const Field field) {
  using namespace latin;

  const auto value = reading[std::size_t(field)];
  if (value == kAny)
    return std::uint16_t(~0u);
  if (field == Field::gender && value == bitOf(Gender::common))
    return bitsOf(Gender::masculine, Gender::feminine);
  return value;
}

constexpr bool agreeOnFields(const Requirement requirement, const Columns& first, const Columns& second) {
  auto fields = std::uint16_t(requirement.same & kFields);
  while (fields != 0) {
    const auto field = Field(std::countr_zero(fields));
    if ((agreeingValues(first, field) & agreeingValues(second, field)) == 0)
      return false;
    fields &= std::uint16_t(fields - 1);
  }
  return true;
}

} // namespace Sager
