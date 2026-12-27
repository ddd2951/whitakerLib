#pragma once

#include "grammar.hpp"
#include "line.hpp"
#include "link.hpp"
#include "world.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace Sager {

struct NamedValue {
  std::string_view name{};
  Field field{};
  std::uint16_t bit{};
};

struct NamedColumn {
  std::string_view name{};
  Field field{};
};

} // namespace Sager

#include "generated/values_generated.inc"

namespace Sager {

template <typename Named, std::size_t Count>
constexpr const Named* findNamed(const Named (&table)[Count], const std::string_view name) {
  for (const auto& each : table)
    if (isSameIgnoringAsciiCase(each.name, name))
      return &each;
  return nullptr;
}

constexpr std::optional<Columns> roleIn(std::string_view names) {
  if (names.empty())
    return std::nullopt;

  Columns wanted{};
  Columns unwanted{};
  while (!names.empty()) {
    auto [name, rest] = nameAndRest(names);
    names = rest;
    const bool isLeftOut = name.starts_with('!');
    name.remove_prefix(isLeftOut ? 1 : 0);

    const auto* const value = findNamed(kValues, name);
    if (value == nullptr)
      return std::nullopt;
    (isLeftOut ? unwanted : wanted)[std::size_t(value->field)] |= value->bit;
  }

  for (std::size_t each = 0; each < wanted.size(); ++each)
    if (wanted[each] != 0)
      unwanted[each] |= std::uint16_t(~wanted[each]);

  return unwanted;
}

inline std::optional<NameAndRest> bracketsIn(const std::string_view line) {
  const auto open = line.find('[');
  if (open == std::string_view::npos || !line.ends_with(']'))
    return std::nullopt;
  return NameAndRest{.name = line.substr(0, open), .rest = line.substr(open + 1, line.size() - open - 2)};
}

struct NamedReadings {
  std::uint16_t word{};
  Numbers which{};
};

enum class WithRole : std::uint8_t {
  keep,
  remove,
};

// INFO: remove civis[masculine] must not take what could be feminine.
constexpr bool hasRole(const Columns& role, const Columns& reading, const WithRole with) {
  return with == WithRole::keep ? couldBe(role, reading) : isPossible(role, reading);
}

inline std::optional<NamedReadings> readingsIn(const Passage& passage, const World& world, const std::string_view line,
                                               const WithRole with) {
  const auto brackets = bracketsIn(line);
  if (!brackets || brackets->rest.empty())
    return std::nullopt;
  auto [name, inside] = *brackets;
  const auto at = takeWord(passage, name);
  if (!at || !name.empty())
    return std::nullopt;

  if (const auto numbers = numbersIn(inside))
    return NamedReadings{.word = *at, .which = *numbers};

  const auto role = roleIn(inside);
  if (!role)
    return std::nullopt;

  NamedReadings out{.word = *at};
  const auto word = passage.words[*at];
  const auto all = readingBits(passage, word);
  for (std::size_t each = 0; each < all.size(); ++each)
    if (world.live.isLeft(word.readings, each) && hasRole(*role, all[each], with))
      out.which.add(std::uint32_t(each));
  return out;
}

inline std::optional<Requirement> requirementIn(std::string_view names) {
  if (names.empty())
    return std::nullopt;

  Requirement out{};
  while (!names.empty()) {
    const auto [name, rest] = nameAndRest(names);
    names = rest;
    if (isSameIgnoringAsciiCase(name, "clause")) {
      out.same |= kSameClause;
      continue;
    }

    const auto* const column = findNamed(kColumns, name);
    if (column == nullptr)
      return std::nullopt;
    out.same |= bitOf(column->field);
  }

  return out;
}

inline std::optional<Match> matchIn(const Passage& passage, std::string_view line) {
  const auto first = takeWord(passage, line);
  const auto second = first ? takeWord(passage, line) : std::nullopt;
  const auto requirement = requirementIn(line);
  if (!second || !requirement)
    return std::nullopt;
  return Match{.first = *first, .second = *second, .requirement = *requirement};
}

inline Readings readingsOf(const NamedReadings& named) { return {.word = named.word, .which = named.which}; }

} // namespace Sager
