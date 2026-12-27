#pragma once

#include "grammar.hpp"
#include "world.hpp"

#include <array>
#include <bit>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace Sager {

inline void gatherClauses(const Passage& passage, const World& world, Scratch& scratch) {
  std::array<std::optional<std::uint16_t>, kMostWords> around{};
  std::array<std::optional<std::uint16_t>, kMostWords> root{};
  std::optional<std::uint16_t> now{};

  for (std::size_t word = 0; word < passage.words.size(); ++word) {
    while (now && *world.clauseEnds[*now] < word)
      now = around[*now];

    if (world.clauseEnds[word]) {
      around[word] = now;
      root[word] = std::uint16_t(rootOfClause(world, word));
      now = std::uint16_t(word);
    }

    scratch.clauseOf[word] = now ? root[*now] : std::nullopt;
  }
}

// INFO: A field it has can still be left open, and then agrees with every value.
constexpr std::uint16_t fieldsOf(const latin::Part of) {
  using enum Field;
  constexpr auto every = bitsOf(Field::part, which, variant);
  constexpr auto nominal = std::uint16_t(every | bitsOf(caseOf, number, gender));
  switch (of) {
    case latin::Part::noun:
    case latin::Part::pronoun:
    case latin::Part::packon:
    case latin::Part::supine:
      return nominal;
    case latin::Part::adjective:
      return std::uint16_t(nominal | bitOf(comparison));
    case latin::Part::numeral:
      return std::uint16_t(nominal | bitOf(numeralSort));
    case latin::Part::participle:
      return std::uint16_t(nominal | bitsOf(tense, voice, mood));
    case latin::Part::verb:
      return std::uint16_t(every | bitsOf(number, tense, voice, mood, person));
    case latin::Part::adverb:
      return std::uint16_t(every | bitOf(comparison));
    case latin::Part::preposition:
      return std::uint16_t(every | bitOf(caseOf));
    case latin::Part::conjunction:
    case latin::Part::interjection:
    case latin::Part::none:
      return every;
    case latin::Part::any:
      return kFields;
  }
  return kFields;
}

constexpr bool hasFields(const Columns& reading, const Requirement requirement) {
  using enum Field;

  auto fields = fieldsOf(latin::Part(std::countr_zero(reading[std::size_t(part)])));
  if (reading[std::size_t(mood)] == bitOf(latin::Mood::infinitive))
    fields &= std::uint16_t(~bitsOf(number, person));
  return (requirement.same & kFields & ~fields) == 0;
}

// INFO: nihil has no case written, so it could be any. A verb has none.
constexpr bool couldBe(const Columns& ruledOut, const Columns& reading) {
  auto open = reading;
  for (const auto field : {Field::caseOf, Field::number, Field::gender})
    if (hasFields(reading, {.same = bitOf(field)}))
      open[std::size_t(field)] |= agreeingValues(reading, field);

  for (std::size_t each = 0; each < open.size(); ++each)
    if ((open[each] & ~ruledOut[each]) == 0)
      return false;
  return true;
}

// NOTE: When it is false, nothing has changed.
// NOTE: The clauses have to be gathered.
inline bool pairUp(const Passage& passage, World& world, const Scratch& scratch, const Requirement requirement,
                   const std::size_t first, const std::size_t second) {
  if ((requirement.same & kSameClause) != 0 && scratch.clauseOf[first] != scratch.clauseOf[second])
    return false;
  if ((requirement.same & kFields) == 0)
    return true;

  const auto a = passage.words[first];
  const auto b = passage.words[second];
  const auto allA = readingBits(passage, a);
  const auto allB = readingBits(passage, b);

  std::bitset<kMostOfOneWord> ofB{};
  for (std::size_t each = 0; each < b.readings.count; ++each)
    ofB[each] = world.live.isLeft(b.readings, each) && hasFields(allB[each], requirement);

  std::bitset<kMostOfOneWord> staysInA{};
  std::bitset<kMostOfOneWord> staysInB{};
  for (std::size_t ofA = 0; ofA < a.readings.count; ++ofA) {
    if (!world.live.isLeft(a.readings, ofA) || !hasFields(allA[ofA], requirement))
      continue;
    for (std::size_t each = 0; each < b.readings.count; ++each) {
      if (!ofB[each] || !agreeOnFields(requirement, allA[ofA], allB[each]))
        continue;
      staysInA.set(ofA);
      staysInB.set(each);
    }
  }
  if (staysInA.none())
    return false;

  for (std::size_t each = 0; each < a.readings.count; ++each)
    if (!staysInA[each])
      world.live.takeAway(a.readings, each);
  for (std::size_t each = 0; each < b.readings.count; ++each)
    if (!staysInB[each])
      world.live.takeAway(b.readings, each);

  return true;
}

// NOTE: scratch.before is the world before the line. No match that is held asks for a clause, so the clauses need not
//  be gathered.
inline bool settle(const Passage& passage, World& world, const Scratch& scratch) {
  std::bitset<kMostWords> changed{};
  for (std::size_t each = 0; each < passage.words.size(); ++each)
    changed[each] = world.live.countLeft(passage.words[each].readings) !=
                    scratch.before.live.countLeft(passage.words[each].readings);

  while (changed.any()) {
    std::bitset<kMostWords> next{};
    for (const auto& match : std::span{world.matches}.first(world.matchCount)) {
      if (!changed[match.first] && !changed[match.second] && !next[match.first] && !next[match.second])
        continue;
      if (isSkipped(world, match.first) || isSkipped(world, match.second))
        continue;

      const auto left = [&](const std::size_t word) { return world.live.countLeft(passage.words[word].readings); };
      const std::array before{left(match.first), left(match.second)};
      if (!pairUp(passage, world, scratch, match.requirement, match.first, match.second))
        return false;

      if (left(match.first) != before[0])
        next.set(match.first);
      if (left(match.second) != before[1])
        next.set(match.second);
    }
    changed = next;
  }

  return true;
}

} // namespace Sager
