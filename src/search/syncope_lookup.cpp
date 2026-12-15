#include "search/syncope_lookup.hpp"

#include "facts.hpp"
#include "search/two_ended_bounds.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace whitaker {

namespace {

namespace rel = relationship;

// INFO: The perfect stem, WORDS' key 3, is always a verb's third column.
inline constexpr std::uint8_t kPerfectStemColumn = 2;

inline constexpr std::size_t kRuleCount = std::to_underlying(latin::Syncope::IS);
using PositionMask = std::uint32_t;
using RuleMask = std::uint8_t;
static_assert(kRuleCount < std::numeric_limits<RuleMask>::digits);
static_assert(facts::kMaxWordCharacters <= std::numeric_limits<PositionMask>::digits);

[[nodiscard]] constexpr std::string_view restoredLetters(const latin::Syncope rule) {
  switch (rule) {
    using enum latin::Syncope;
    case II:
    case IER:
      return "v";
    case S:
      return "vi";
    case R:
      return "ve";
    case IS:
      return "is";
    case NONE:
      break;
  }
  return {};
}

[[nodiscard]] bool endsInPerfect(const rel::Program program) {
  const auto readingAt = [](std::uint32_t cursor) {
    latin::packed::Reading reading{};
    std::uint16_t lexeme = std::numeric_limits<std::uint16_t>::max();
    std::uint16_t description{};
    rel::nextReading(cursor, lexeme, reading, description);
    return reading;
  };
  const std::uint32_t end = program.begin + program.count;
  const std::uint16_t lastEntry = rel::readingEntry(end - 1);
  bool hasPerfectVerb = false;
  for (std::uint32_t i = program.begin; i < end; ++i) {
    const auto reading = readingAt(i);
    if (reading.entry != lastEntry)
      continue;
    if (reading.stem > kPerfectStemColumn)
      return false;
    if (reading.stem == kPerfectStemColumn && reading.part == latin::Part::verb)
      hasPerfectVerb = true;
  }
  return hasPerfectVerb;
}

// NOTE: Takes the trie, so kPerfectNodes can be built by walking the generated one.
[[nodiscard]] constexpr bool trieStep(const auto& trie, unsigned& node, const char letter) {
  const int index = facts::letterIndex(letter);
  if (index < 0)
    return false;
  const auto& current = trie[node];
  const std::uint32_t letterBit = std::uint32_t{1} << index;
  if (!(current.mask & letterBit))
    return false;
  const auto preceding = current.mask & (letterBit - 1);
  node = current.first + static_cast<unsigned>(std::popcount(preceding));
  return true;
}

// INFO: Empty when `added` runs out before deciding.
[[nodiscard]] constexpr std::optional<bool> fitsAfterAdding(unsigned node, const std::string_view added) {
  for (const char c : added | std::views::reverse)
    if (!trieStep(syncope::kPerfectSuffixes, node, c))
      return false;
    else if (syncope::kPerfectSuffixes[node].end)
      return true;
  return std::nullopt;
}

// INFO: ruleMask has bit `rule` set where that rule's added letters can end a perfect suffix.
struct PerfectNode {
  std::uint32_t mask{};
  std::uint8_t first{};
  bool end{};
  RuleMask ruleMask{};
};
static_assert(std::is_trivially_copyable_v<PerfectNode>);
static_assert(sizeof(PerfectNode) == sizeof(syncope::PerfectSuffixNode));

// NOTE: Undecided counts as fitting, which only keeps a position. Only ii and ier are left undecided, at s and nt,
//  where they never start.
inline constexpr auto kPerfectNodes = [] {
  std::array<PerfectNode, std::size(syncope::kPerfectSuffixes)> nodes{};
  for (unsigned node = 0; node < nodes.size(); ++node) {
    const auto& generated = syncope::kPerfectSuffixes[node];
    nodes[node] = {.mask = generated.mask, .first = generated.first, .end = generated.end, .ruleMask = 0};
    for (std::uint8_t rule = 1; rule <= kRuleCount; ++rule)
      if (fitsAfterAdding(node, restoredLetters(latin::Syncope{rule})).value_or(true))
        nodes[node].ruleMask |= static_cast<RuleMask>(1u << rule);
  }
  return nodes;
}();

[[nodiscard]] constexpr bool perfectStep(unsigned& node, const char letter) {
  return trieStep(kPerfectNodes, node, letter);
}

inline constexpr std::size_t kTailHeadLength = 2;

struct TailHead {
  std::array<RuleMask, kTailHeadLength + 1> fits{};
  std::uint8_t node{};
  std::uint8_t depth{};
  bool atSuffixEnd{};
  friend bool operator==(const TailHead&, const TailHead&) = default;
};
static_assert(std::is_trivially_copyable_v<TailHead>);
static_assert(kPerfectNodes.size() <= 256);
// INFO: Empty when no rule can follow these last two letters.
[[nodiscard]] consteval std::optional<TailHead> makeTailHead(const std::array<char, kTailHeadLength>& letters) {
  TailHead head{};
  unsigned node = 0;
  for (unsigned depth = 0;; ++depth) {
    head.fits[depth] = kPerfectNodes[node].ruleMask;
    head.node = static_cast<std::uint8_t>(node);
    head.depth = static_cast<std::uint8_t>(depth);
    if (kPerfectNodes[node].end) {
      head.atSuffixEnd = true;
      break;
    }
    if (depth == letters.size() || !perfectStep(node, letters[depth]))
      break;
  }
  // NOTE: With no suffix end, a rule must sit in the last depth + 1 letters, and only ii fits in two.
  if (!head.atSuffixEnd && head.depth < kTailHeadLength && !(head.depth == 1 && letters[0] == 'i' && letters[1] == 'i'))
    return std::nullopt;
  return head;
}

inline constexpr auto kAllTailHeads = [] {
  std::array<std::optional<TailHead>, facts::kLetterCount * facts::kLetterCount> heads{};

  for (unsigned last = 0; last < facts::kLetterCount; ++last)
    for (unsigned before = 0; before < facts::kLetterCount; ++before)
      heads[last * facts::kLetterCount + before] =
          makeTailHead({facts::kLatinLetters[last], facts::kLatinLetters[before]});

  return heads;
}();

inline constexpr auto kDistinctTailHeads = [] {
  std::array<TailHead, kAllTailHeads.size()> states{};
  std::size_t count = 0;
  for (const auto& head : kAllTailHeads)
    if (head && !std::ranges::contains(std::span(states).first(count), *head))
      states[count++] = *head;
  return std::pair{states, count};
}();

inline constexpr auto kTailHeadStates = [] {
  std::array<TailHead, kDistinctTailHeads.second> states{};
  std::ranges::copy_n(kDistinctTailHeads.first.begin(), states.size(), states.begin());
  return states;
}();
inline constexpr std::uint8_t kNoSyncope = 255;
inline constexpr std::uint8_t kNoTailHead = 254;
static_assert(kTailHeadStates.size() < kNoTailHead);

inline constexpr auto kTailHeadIndex = [] {
  std::array<std::uint8_t, kAllTailHeads.size()> index{};
  index.fill(kNoSyncope);
  for (auto&& [slot, head] : std::views::zip(index, kAllTailHeads))
    if (head)
      slot = static_cast<std::uint8_t>(std::ranges::find(kTailHeadStates, *head) - kTailHeadStates.begin());
  return index;
}();

[[nodiscard]] constexpr bool isLowercaseAscii(const char c) { return c >= 'a' && c <= 'z'; }

[[nodiscard]] std::uint8_t tailHeadIndexOf(const std::string_view word) {
  const std::size_t n = word.size();
  const char last = facts::lowerLetter(word[n - 1]), before = facts::lowerLetter(word[n - 2]);
  if (!isLowercaseAscii(last) || !isLowercaseAscii(before))
    return kNoTailHead;
  return kTailHeadIndex[static_cast<unsigned>(last - 'a') * facts::kLetterCount + static_cast<unsigned>(before - 'a')];
}

struct PerfectTail {
  std::array<RuleMask, facts::kMaxWordCharacters + 1> fits{};
  std::uint8_t depth{};
  bool atSuffixEnd{};
};
static_assert(std::is_trivially_copyable_v<PerfectTail>);

// NOTE: The walk never checks the root, so no perfect suffix may be empty.
static_assert(!kPerfectNodes[0].end);
[[nodiscard]] PerfectTail makePerfectTail(const std::string_view word, const TailHead* const head) {
  PerfectTail perfect{};
  unsigned node = 0;
  const std::size_t n = word.size();

  if (head) {
    std::ranges::copy(head->fits, perfect.fits.begin());
    perfect.depth = head->depth;
    perfect.atSuffixEnd = head->atSuffixEnd;

    if (perfect.atSuffixEnd || perfect.depth < kTailHeadLength)
      return perfect;

    node = head->node;
  }

  unsigned depth = perfect.depth;

  for (const char c : word.substr(0, n - depth) | std::views::reverse) {
    if (!perfectStep(node, c))
      break;

    ++depth;
    perfect.fits[depth] = kPerfectNodes[node].ruleMask;

    if (kPerfectNodes[node].end) {
      perfect.atSuffixEnd = true;
      break;
    }
  }

  perfect.depth = static_cast<std::uint8_t>(depth);
  return perfect;
}

[[nodiscard]] bool fitsPerfectSuffix(const PerfectTail& perfect, const std::size_t tail, const std::uint8_t rule) {
  if (perfect.atSuffixEnd && perfect.depth <= tail)
    return true;

  return (perfect.fits[tail] & (1u << rule)) != 0;
}

using SyncopePositions = std::array<PositionMask, kRuleCount + 1>;

[[nodiscard]] SyncopePositions findSyncopePositions(const std::string_view word, const PerfectTail& perfect) {
  SyncopePositions positions{};
  const auto mark = [&positions](const latin::Syncope rule, const std::size_t at) {
    positions[std::to_underlying(rule)] |= PositionMask{1} << at;
  };
  using enum latin::Syncope;
  const std::size_t n = word.size();
  // INFO: With no suffix end, a rule can only sit where the walk reached, so the scan starts there.
  const std::size_t first = !perfect.atSuffixEnd && perfect.depth + 1u < n ? n - 1 - perfect.depth : 0;
  for (std::size_t i = first; i < n; ++i) {
    const char current = word[i];
    const char next = i + 1 < n ? word[i + 1] : '\0';
    if (next == 's') {
      if (i + 2 < n && (current == 'a' || current == 'e' || current == 'i' || current == 'o'))
        mark(S, i);
    } else if (next == 'r') {
      if (i > 0 && i + 2 < n && (current == 'a' || current == 'e' || current == 'o'))
        mark(R, i);
    } else if (next == 'i' && current == 'i')
      mark(II, i);
    if (current == 'i' && next == 'e' && i + 3 < n && word[i + 2] == 'r')
      mark(IER, i);
    if ((current == 's' || current == 'x') && i + 2 < n)
      mark(IS, i);
  }
  return positions;
}

} // namespace

// INFO: Five rules, in order, each trying the word's positions from the end; the
//  first full form the image holds ends the rule, and a perfect the search:
//   1  ii => ivi                    audiit    => audivit
//   2  as => avis, also es, is, os  amasti    => amavisti
//   3  ar => aver, also er, or      amarunt   => amaverunt
//   4  ier => iver                  audierunt => audiverunt
//   5  s => sis, x => xis           admisse   => admisisse
Syncope syncopeLookup(const std::string_view word) {
  // NOTE: The shortest rule needs two letters (ii), and every rule adds a letter.
  if (word.size() < 2 || word.size() >= facts::kMaxWordCharacters)
    return {};
  const std::uint8_t headIndex = tailHeadIndexOf(word);
  if (headIndex == kNoSyncope)
    return {};
  const TailHead* const head = headIndex == kNoTailHead ? nullptr : &kTailHeadStates[headIndex];

  // NOTE: Lowercased only, not folded u/v and i/j, as WORDS does. Fixed buffers: this runs where nothing may throw.
  std::array<char, facts::kMaxWordCharacters> lowerLetters{};
  std::ranges::transform(word, lowerLetters.begin(), facts::lowerLetter);
  const std::string_view lowered{lowerLetters.data(), word.size()};

  const PerfectTail perfect = makePerfectTail(lowered, head);
  const auto positions = findSyncopePositions(lowered, perfect);

  // NOTE: The rule loop would return the same; this skips it for the many words with no position.
  if (std::ranges::all_of(positions, [](const PositionMask mask) { return mask == 0; }))
    return {};
  // INFO: A position whose restored form can't end in a perfect suffix can't return. Below the lowest one that can,
  //  the rule would only end; above it, a lookup that finds something still ends the rule, so those stay.
  for (std::uint8_t rule = 1; rule <= kRuleCount; ++rule) {
    PositionMask todo = positions[rule];
    while (todo &&
           !fitsPerfectSuffix(perfect, lowered.size() - 1 - static_cast<std::size_t>(std::countr_zero(todo)), rule))
      todo &= todo - 1;
    while (todo) {
      const std::size_t at = static_cast<std::size_t>(std::bit_width(todo) - 1);
      todo ^= PositionMask{1} << at;
      const std::string_view added = restoredLetters(latin::Syncope{rule});
      if (lowered.size() + added.size() > facts::kMaxWordCharacters)
        continue;
      Syncope found{.length = static_cast<std::uint8_t>(lowered.size() + added.size()), .rule = rule};
      const auto tail = std::ranges::copy(lowered.substr(0, at + 1), found.letters.begin()).out;
      std::ranges::copy(lowered.substr(at + 1), std::ranges::copy(added, tail).out);
      const auto program = rel::lookup(found.restored());
      if (program.count == 0)
        continue;
      // NOTE: Rule 5 drops its readings before testing, so its test never fires. Rule 2 is tested like the others
      //  since the quantasvis-syncope fix in the WORDS compared against.
      if (endsInPerfect(program))
        return found;
      break;
    }
  }
  return {};
}

} // namespace whitaker
