#pragma once

#include "book.hpp"
#include "line.hpp"
#include "link.hpp"
#include "outcome.hpp"
#include "text.hpp"
#include "world.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>

#ifdef __cpp_impl_reflection
namespace Sager::tag {
// INFO: I tried const char* first, but GCC 16 does not take it in an annotation, so I made it an array.
struct Man {
  char says[96]{};
};
} // namespace Sager::tag
#define SAGER_MAN(says) [[= ::Sager::tag::Man{says}]]
#else
#define SAGER_MAN(says)
#endif

namespace Sager {

inline constexpr std::size_t kMostOfGroupName = 1024;

inline bool areStillPossible(const Passage& passage, const World& world, const Readings chosen) {
  const auto wordReadings = passage.words[chosen.word].readings;
  return std::ranges::all_of(chosen.which, [&](const std::uint32_t reading) {
    return reading < wordReadings.count && world.live.isLeft(wordReadings, reading);
  });
}

inline bool canBeLinked(const World& world, const std::size_t first, const std::size_t second) {
  return first != second && !isSkipped(world, first) && !isSkipped(world, second);
}

inline std::size_t startOfClause(const World& world, const std::size_t last) {
  std::size_t first = 0;
  for (std::size_t each = 0; each < last; ++each)
    if (const auto end = world.clauseEnds[each]; end && *end < last)
      first = std::max(first, *end + std::size_t{1});
  return first;
}

inline std::optional<std::size_t> clauseAround(const World& world, const std::size_t word) {
  for (std::size_t each = word + 1; each-- > 0;)
    if (const auto end = world.clauseEnds[each]; end && *end >= word)
      return each;
  return std::nullopt;
}

inline bool isCutByClause(const World& world, const std::size_t first, const std::size_t last) {
  for (std::size_t each = 0; each <= last; ++each) {
    const auto end = world.clauseEnds[each];
    if (end && ((each < first && *end >= first && *end < last) || (each > first && *end > last)))
      return true;
  }
  return false;
}

inline std::optional<std::size_t> openGroup(const History& history) {
  for (std::size_t each = history.now; each-- > 0;)
    if (const auto line = std::string_view{history.lines[each]}; after(line, "group") && !line.contains('\n'))
      return each;
  return std::nullopt;
}

inline Outcome step(const Book& book, SentenceAt& open, const bool isForward) {
  if (book.text.empty())
    return {.ran = Ran::noBook};

  if (open.isOwn && open.at != 0 && !isForward) {
    open.isOwn = false;
    return {};
  }

  auto to = open;
  while (const auto at = isForward ? sentenceAfter(book.text, to.at) : sentenceBefore(book.text, to.at)) {
    to = {.at = *at, .number = isForward ? to.number + 1 : to.number - 1};
    if (!hasNothingToSolve(book.text, to.at)) {
      open = to;
      return {};
    }
  }
  return {.ran = Ran::noMoreSentences};
}

} // namespace Sager

// INFO: Each function is a command. The caller gives what it takes by &, and the line gives the rest.
// NOTE: A command that fails has changed nothing.
namespace Sager::commands {

SAGER_MAN("shows this list, or only the command you name")
inline Outcome help(const std::string_view command) { return {.shown = Shown::manual, .helpWith = command}; }

SAGER_MAN("opens a sentence of your own")
inline Outcome read(Passage& passage, Scratch& scratch, const std::string_view text) {
  auto& next = scratch.unopened;
  if (text.size() > kMostText || !findWords(next, text))
    return {.ran = Ran::tooLong};
  if (next.words.empty())
    return {.ran = Ran::noWords};

  ReadingsAt before{};
  for (std::size_t each = 0; each < next.words.size(); ++each) {
    auto& word = next.words[each];

    auto status = whitaker::append(next.result, text.substr(word.at, word.size), whitaker::Marks::folded);
    // INFO: A word that is too long goes in empty, so that the words after it keep their place.
    if (status == whitaker::Status::inputTooLong)
      status = whitaker::append(next.result, "");
    if (status != whitaker::Status::ok)
      return {.ran = Ran::outOfMemory};

    const auto readings = whitaker::readings(next.result, whitaker::WordIndex{each});
    const auto room = LiveReadings::roomAfter(before, readings.size());
    if (readings.size() > kMostOfOneWord || !room)
      return {.ran = Ran::tooLong};

    word.firstReading = std::uint16_t(next.bits.size());
    word.readings = *room;
    before = *room;
    for (const auto& reading : readings)
      next.bits.push_back(readingBits(latin::packed::grammarOf(reading)));
  }

  std::swap(passage, next);
  return {};
}

SAGER_MAN("opens a sentence of the book by its number, with what you did to it")
inline Outcome open(const Book& book, SentenceAt& open, const Options number) {
  if (book.text.empty())
    return {.ran = Ran::noBook};

  const auto at = number.size() == 1 ? sentenceNumbered(book.text, number[0]) : std::nullopt;
  if (!at)
    return {.ran = Ran::noSuchOption};

  open = {.at = *at, .number = number[0]};
  return {};
}

SAGER_MAN("opens the next sentence of the book, past those that are a heading or ignored")
inline Outcome next(const Book& book, SentenceAt& open) { return step(book, open, true); }

SAGER_MAN("opens the sentence before it in the book, past those that are a heading or ignored")
inline Outcome back(const Book& book, SentenceAt& open) { return step(book, open, false); }

SAGER_MAN("shows the book with your meanings from that sentence on, or from where you are without a number")
inline Outcome text(const Book& book, const SentenceAt& open, const Options from) {
  if (book.text.empty())
    return {.ran = Ran::noBook};
  if (from.size() > 1)
    return {.ran = Ran::noSuchOption};

  const auto at = from.empty() ? std::optional{open.at} : sentenceNumbered(book.text, from[0]);
  if (!at)
    return {.ran = Ran::noSuchOption};
  return {.shown = Shown::text, .sentence = *at};
}

SAGER_MAN("shows what can stand in brackets, and what match can ask for")
inline Outcome names() { return {.shown = Shown::names}; }

SAGER_MAN("shows the words, or where you are without any")
inline Outcome check(const NamedWords words) { return {.words = words}; }

SAGER_MAN("goes to one or more words, qui 2 is the second qui")
inline Outcome select(NamedWords& selected, const NamedWords words) {
  if (words.empty())
    return {.ran = Ran::noSuchOption};
  selected = words;
  return {};
}

SAGER_MAN("goes back to the whole sentence")
inline Outcome deselect(NamedWords& selected) {
  selected = {};
  return {};
}

SAGER_MAN("takes readings away, by number or by name as in qui[verb]")
inline Outcome remove(const Passage& passage, World& world, const Readings chosen) {
  if (!areStillPossible(passage, world, chosen))
    return {.ran = Ran::noSuchOption};
  if (isSkipped(world, chosen.word))
    return {.ran = Ran::doesNotFit};

  const auto wordReadings = passage.words[chosen.word].readings;
  const auto stays = [&](const std::size_t each) {
    return world.live.isLeft(wordReadings, each) && !std::ranges::contains(chosen.which, each);
  };
  // NOTE: A word is never left without readings.
  if (std::ranges::none_of(std::views::iota(std::size_t{0}, std::size_t{wordReadings.count}), stays))
    return {.ran = Ran::doesNotFit};

  for (const auto reading : chosen.which)
    world.live.takeAway(wordReadings, reading);
  return {};
}

SAGER_MAN("takes all the other readings away, !nominative means any but that")
inline Outcome keep(const Passage& passage, World& world, const ReadingsToKeep chosen) {
  if (!areStillPossible(passage, world, chosen))
    return {.ran = Ran::noSuchOption};
  if (chosen.which.empty() || isSkipped(world, chosen.word))
    return {.ran = Ran::doesNotFit};

  const auto wordReadings = passage.words[chosen.word].readings;
  world.live.takeAllAway(wordReadings);
  for (const auto reading : chosen.which)
    world.live.giveBack(wordReadings, reading);
  return {};
}

SAGER_MAN("keeps the readings that agree, in number, case or more, and clause asks for the same clause")
inline Outcome match(const Passage& passage, World& world, Scratch& scratch, const Match pair) {
  if (!canBeLinked(world, pair.first, pair.second))
    return {.ran = Ran::doesNotFit};
  if (world.matchCount == world.matches.size())
    return {.ran = Ran::tooManyLinks};

  gatherClauses(passage, world, scratch);
  if (!pairUp(passage, world, scratch, pair.requirement, pair.first, pair.second))
    return {.ran = Ran::doesNotFit};

  // INFO: That they share a clause is asked once and not kept, because clauses are marked one piece at a time.
  auto held = pair;
  held.requirement.same &= kFields;
  if (held.requirement.same != 0)
    world.matches[world.matchCount++] = held;
  return {};
}

SAGER_MAN("draws an arc over two words that belong together, or under them")
inline Outcome tie(World& world, const ArcLink arc) {
  if (!canBeLinked(world, arc.first, arc.second))
    return {.ran = Ran::doesNotFit};
  if (world.arcCount == world.arcs.size())
    return {.ran = Ran::tooManyLinks};

  world.arcs[world.arcCount++] = arc;
  return {};
}

// NOTE: It takes the world only so that its line is kept in the history.
SAGER_MAN("makes everything from here up to done one step in the history")
inline Outcome group([[maybe_unused]] World& world, const std::string_view name) {
  if (name.empty())
    return {.ran = Ran::noSuchOption};
  if (name.size() > kMostOfGroupName)
    return {.ran = Ran::tooLong};
  return {};
}

SAGER_MAN("ends the group that is open")
inline Outcome done(History& history) {
  const auto group = openGroup(history);
  if (!group)
    return {.ran = Ran::noGroup};
  if (*group + 1 == history.now)
    return {.ran = Ran::emptyGroup};

  auto& whole = history.lines[*group];
  for (auto each = *group + 1; each < history.now; ++each)
    whole += '\n' + history.lines[each];
  whole += "\ndone";

  history.now = *group + 1;
  history.lines.resize(history.now);
  return {};
}

SAGER_MAN("marks a clause by its first and last word, or only by its last when it follows another clause")
inline Outcome clause(World& world, const NamedWords words) {
  if (words.size() != 1 && words.size() != 2)
    return {.ran = Ran::noSuchOption};

  const auto last = std::size_t(words.back());
  const auto first = words.size() == 2 ? std::size_t(words[0]) : startOfClause(world, last);
  if (first > last || isCutByClause(world, first, last))
    return {.ran = Ran::doesNotFit};

  world.clauseEnds[first] = std::uint16_t(last);
  return {};
}

SAGER_MAN("makes the clause of the first word go on with the clause of the second")
inline Outcome resume(World& world, const NamedWords words) {
  if (words.size() != 2)
    return {.ran = Ran::noSuchOption};

  const auto piece = clauseAround(world, words[0]);
  const auto goesOnWith = clauseAround(world, words[1]);
  if (!piece || !goesOnWith)
    return {.ran = Ran::doesNotFit};

  // NOTE: Never in a circle, or it would have no start.
  for (auto each = goesOnWith; each; each = world.resumes[*each])
    if (*each == *piece)
      return {.ran = Ran::doesNotFit};

  world.resumes[*piece] = std::uint16_t(*goesOnWith);
  return {};
}

// NOTE: It only clears what was there. The text stays in the line, and runOne notes which line that is.
SAGER_MAN("writes what you think a word means under it, or takes that away without a text")
inline Outcome meaning(World& world, const Gloss gloss) {
  if (gloss.text.size() > kMostOfGloss)
    return {.ran = Ran::tooLong};

  world.glosses[gloss.word] = std::nullopt;
  return {};
}

SAGER_MAN("blacks out words that are not to be solved, or the whole sentence without any")
inline Outcome ignore(const Passage& passage, World& world, const NamedWords words) {
  skipWords(passage, world, words, Skip::ignored);
  return {};
}

SAGER_MAN("makes words a heading, which is not solved either, or the whole sentence without any")
inline Outcome heading(const Passage& passage, World& world, const NamedWords words) {
  skipWords(passage, world, words, Skip::heading);
  return {};
}

SAGER_MAN("shows the lines that bring you back here")
inline Outcome save() { return {.shown = Shown::save}; }

SAGER_MAN("shows what you changed, each with its number for go")
inline Outcome history() { return {.shown = Shown::history}; }

SAGER_MAN("goes to after the change with that number, go 0 is before the first")
inline Outcome go(History& history, const Options number) {
  if (number.size() != 1 || number[0] > history.lines.size())
    return {.ran = Ran::noSuchOption};

  history.now = number[0];
  return {};
}

} // namespace Sager::commands
