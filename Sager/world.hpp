#pragma once

#include "grammar.hpp"
#include "live_readings.hpp"
#include "short_list.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace Sager {

// TODO: Explore overlapping sections for a text without full stops, which is too long to open.
inline constexpr std::size_t kMostWords = 1024;
inline constexpr std::size_t kMostText = 16 * 1024;
inline constexpr std::size_t kMostOfOneWord = 256;

struct PassageWord {
  std::uint16_t at{};
  std::uint16_t size{};
  std::uint16_t firstReading{};
  ReadingsAt readings{};
  // INFO: Counts the words with its spelling, from 1, or 0 when it is the only one.
  std::uint16_t number{};
};

struct Passage {
  std::string text{};
  std::vector<PassageWord> words{};
  whitaker::Result result{};
  std::vector<Columns> bits{};
};
static_assert(kMostText <= 0xffff && LiveReadings::kRoom <= 0x10000);

enum class Skip : std::uint8_t {
  none,
  heading,
  ignored,
};

struct Match {
  std::uint16_t first{};
  std::uint16_t second{};
  Requirement requirement{};
};

// TODO: UI leaking in, so arcs can get drawn.
struct ArcLink {
  std::uint16_t first{};
  std::uint16_t second{};
  bool isUnder{};
};

// INFO: A World is copied before every line, so its room is fixed.
inline constexpr std::size_t kMostLinks = 1024;

struct World {
  LiveReadings live{};

  std::array<Skip, kMostWords> skips{};
  // INFO: The line of the history that wrote it.
  std::array<std::optional<std::uint32_t>, kMostWords> glosses{};

  // INFO: Both are kept at the word a clause starts on: its last word, and the start of the clause it goes on with.
  std::array<std::optional<std::uint16_t>, kMostWords> clauseEnds{};
  std::array<std::optional<std::uint16_t>, kMostWords> resumes{};

  std::array<Match, kMostLinks> matches{};
  std::uint16_t matchCount{};
  std::array<ArcLink, kMostLinks> arcs{};
  std::uint16_t arcCount{};
};

using Options = std::span<const std::uint32_t>;

struct Readings {
  std::uint16_t word{};
  Options which{};
};

struct ReadingsToKeep : Readings {};

struct Gloss {
  std::uint16_t word{};
  std::string_view text{};
};
inline constexpr std::size_t kMostOfGloss = 256;

using NamedWords = ShortList<64>;

struct History {
  // NOTE: A view into a line is only good until the next line runs.
  std::vector<std::string> lines{};
  std::size_t now{};
};

struct Scratch {
  World tried{};
  World before{};
  World beforeGroup{};

  std::array<std::optional<std::uint16_t>, kMostWords> clauseOf{};

  Passage unopened{};
  // NOTE: Views of the book, for the words of unopened.
  std::array<std::string_view, kMostWords> glosses{};
};

struct SentenceAt {
  std::size_t at{};
  std::size_t number{};
  // INFO: With a sentence of your own open, the rest says where you left the book.
  bool isOwn{};
  friend bool operator==(const SentenceAt&, const SentenceAt&) = default;
};

// NOTE: Too large for the stack, and to copy.
struct Session {
  Passage passage{};
  World world{};
  NamedWords selected{};
  History history{};

  SentenceAt open{};
  bool hasBrokenWork{};

  Scratch scratch{};
};

static_assert(std::is_trivially_copyable_v<World> && std::is_trivially_copyable_v<NamedWords>);

inline std::string_view textOf(const Passage& passage) { return passage.text; }

inline std::string_view spellingOf(const Passage& passage, const std::size_t word) {
  return textOf(passage).substr(passage.words[word].at, passage.words[word].size);
}

inline std::string nameOfWord(const Passage& passage, const std::size_t word) {
  const auto number = passage.words[word].number;
  return std::string{spellingOf(passage, word)} + (number == 0 ? "" : ' ' + std::to_string(number));
}

inline std::span<const Columns> readingBits(const Passage& passage, const PassageWord& word) {
  return std::span{passage.bits}.subspan(word.firstReading, word.readings.count);
}

inline bool isSkipped(const World& world, const std::size_t word) { return world.skips[word] != Skip::none; }

inline void skipWords(const Passage& passage, World& world, const NamedWords& words, const Skip skip) {
  if (words.empty())
    std::fill_n(world.skips.begin(), passage.words.size(), skip);
  for (const auto word : words)
    world.skips[word] = skip;
}

inline std::size_t rootOfClause(const World& world, std::size_t first) {
  while (const auto before = world.resumes[first])
    first = *before;
  return first;
}

// NOTE: Only good as long as the world is.
inline auto visibleArcs(const World& world) {
  return std::span{world.arcs}.first(world.arcCount) | std::views::filter([&world](const ArcLink& arc) {
           return !isSkipped(world, arc.first) && !isSkipped(world, arc.second);
         });
}

inline void resetWorld(World& world, const Passage& passage) {
  std::fill_n(world.skips.begin(), passage.words.size(), Skip::none);
  std::fill_n(world.glosses.begin(), passage.words.size(), std::nullopt);
  std::fill_n(world.clauseEnds.begin(), passage.words.size(), std::nullopt);
  std::fill_n(world.resumes.begin(), passage.words.size(), std::nullopt);
  world.matchCount = 0;
  world.arcCount = 0;
  for (const auto& word : passage.words)
    world.live.giveAllBack(word.readings);
}

inline void close(Session& session) {
  session.passage = {};
  session.selected = {};
  session.history = {};
  session.open = {};
  session.hasBrokenWork = false;
}

} // namespace Sager
