#pragma once

#include "annotations.hpp"
#include "book.hpp"
#include "conllu.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Sager {

enum class Alike : std::uint8_t {
  no,
  yes,
  joined,
};

struct Spot {
  std::uint32_t theirs{};
  std::uint32_t ours{};
};

using Spellings = std::vector<std::string>;
using SpellingsSpan = std::span<const std::string>;

inline bool isJoinedFrom(const std::string_view whole, const std::string_view first, const std::string_view second) {
  return whole.size() == first.size() + second.size() && whole.starts_with(first) && whole.ends_with(second);
}

inline Alike alikeAt(const SpellingsSpan theirs, const SpellingsSpan ours, const Spot at) {
  if (at.theirs >= theirs.size() || at.ours >= ours.size())
    return Alike::no;
  if (theirs[at.theirs] == ours[at.ours])
    return Alike::yes;

  if (at.theirs + 1 < theirs.size() && isJoinedFrom(ours[at.ours], theirs[at.theirs], theirs[at.theirs + 1]))
    return Alike::joined;
  return Alike::no;
}

using Places = std::unordered_map<std::string_view, std::vector<std::uint32_t>>;

inline Places placesOf(const Spellings& words) {
  Places out{};
  for (std::uint32_t at = 0; at < words.size(); ++at)
    out[words[at]].push_back(at);
  return out;
}

inline constexpr std::size_t kTooCommon = 60;
inline constexpr std::size_t kMostStarts = 4;

// INFO: Starts this close count as one, because their file can have two words where the book has one.
inline constexpr std::uint32_t kCloseStarts = 6;

inline std::vector<std::uint32_t> likelyStarts(const SpellingsSpan sentence, const Places& places) {
  std::unordered_map<std::uint32_t, double> votes{};
  const auto vote = [&](const std::string& word, const std::uint32_t at) {
    const auto found = places.find(word);
    if (found == places.end() || found->second.size() > kTooCommon)
      return;
    for (const auto place : found->second)
      votes[(place - std::min(place, at)) / kCloseStarts] += 1.0 / double(found->second.size());
  };
  for (std::uint32_t at = 0; at < sentence.size(); ++at) {
    vote(sentence[at], at);
    if (at + 1 < sentence.size())
      vote(sentence[at] + sentence[at + 1], at);
  }

  std::vector<std::pair<double, std::uint32_t>> ranked{};
  for (const auto& [start, count] : votes) {
    const auto next = votes.find(start + 1);
    ranked.emplace_back(count + (next == votes.end() ? 0 : next->second), start * kCloseStarts);
  }
  const auto most = std::min(kMostStarts, ranked.size());
  std::ranges::partial_sort(ranked, ranked.begin() + std::ptrdiff_t(most), std::greater{});

  std::vector<std::uint32_t> out{};
  for (const auto& [count, start] : ranked | std::views::take(most))
    out.push_back(start);
  return out;
}

inline Spot stepFrom(const Spot at, const Alike alike) {
  return {.theirs = at.theirs + (alike == Alike::joined ? 2 : 1), .ours = at.ours + 1};
}

// INFO: What a word that is the same is worth, where each word skipped on either side costs one.
inline constexpr std::int32_t kWorth = 4;

// NOTE: This is Smith-Waterman, made for DNA. The sentence is the short read, the book is the genome, and a word is a
//  base. A word split in two in the file is the one thing added.
inline std::vector<Spot> sameWords(const SpellingsSpan theirs, const SpellingsSpan ours) {
  const auto width = ours.size() + 1;
  std::vector<std::int32_t> worths((theirs.size() + 1) * width);
  const auto worthFrom = [&](const Spot at) -> std::int32_t& { return worths[at.theirs * width + at.ours]; };
  const auto worthWith = [&](const Spot at) {
    const auto alike = alikeAt(theirs, ours, at);
    const auto next = stepFrom(at, alike);
    return alike == Alike::no ? 0 : kWorth * std::int32_t(next.theirs - at.theirs) + worthFrom(next);
  };

  Spot at{};
  for (auto their = std::uint32_t(theirs.size()); their-- > 0;)
    for (auto our = std::uint32_t(ours.size()); our-- > 0;) {
      const Spot here{.theirs = their, .ours = our};
      worthFrom(here) = std::max({worthWith(here), worthFrom({their + 1, our}) - 1, worthFrom({their, our + 1}) - 1});
      if (worthFrom(here) > worthFrom(at))
        at = here;
    }

  std::vector<Spot> out{};
  while (worthFrom(at) > 0) {
    if (worthWith(at) == worthFrom(at)) {
      const auto next = stepFrom(at, alikeAt(theirs, ours, at));
      for (auto each = at.theirs; each < next.theirs; ++each)
        out.push_back({.theirs = each, .ours = at.ours});
      at = next;
    } else if (worthFrom({at.theirs, at.ours + 1}) - 1 == worthFrom(at))
      ++at.ours;
    else
      ++at.theirs;
  }
  return out;
}

// NOTE: Tried on Caesar and eight other books. Fewer than five words are often a quote or a common phrase.
inline bool isSameSentence(const std::size_t found, const std::size_t words) {
  return found >= 5 && found * 10 >= words * 6;
}

using Pairs = std::vector<std::optional<std::uint32_t>>;

// INFO: The best match first, and then what is left before and after it.
inline void pairBetween(Pairs& pairs, const SpellingsSpan theirs, const SpellingsSpan ours, const Spot begin,
                        const Spot end) {
  if (begin.theirs >= end.theirs || begin.ours >= end.ours)
    return;
  const auto spots = sameWords(theirs.subspan(begin.theirs, end.theirs - begin.theirs),
                               ours.subspan(begin.ours, end.ours - begin.ours));
  if (spots.empty())
    return;

  for (const auto spot : spots)
    pairs[begin.theirs + spot.theirs] = begin.ours + spot.ours;

  const auto first = spots.front();
  const auto last = spots.back();
  pairBetween(pairs, theirs, ours, begin, {.theirs = begin.theirs + first.theirs, .ours = begin.ours + first.ours});
  pairBetween(pairs, theirs, ours, {.theirs = begin.theirs + last.theirs + 1, .ours = begin.ours + last.ours + 1}, end);
}

inline constexpr std::uint32_t kWidestGap = 200;

inline void pairGaps(Pairs& pairs, const SpellingsSpan theirs, const SpellingsSpan ours) {
  std::optional<Spot> last{};
  for (std::uint32_t at = 0; at < pairs.size(); ++at) {
    if (!pairs[at])
      continue;
    const Spot here{.theirs = at, .ours = *pairs[at]};
    const bool isAfter = last && here.ours > last->ours;
    if (isAfter && here.theirs - last->theirs <= kWidestGap && here.ours - last->ours <= kWidestGap)
      pairBetween(pairs, theirs, ours, {.theirs = last->theirs + 1, .ours = last->ours + 1}, here);
    last = here;
  }
}

inline bool isShortened(const std::string_view word) {
  return word.find_first_not_of("IVXLCDM") == word.npos ||
         std::ranges::contains(kPraenomina, word, &ShortWord::written);
}

inline void pairShortened(Pairs& pairs, const std::span<const std::string_view> book) {
  for (std::size_t at = 1; at + 1 < pairs.size(); ++at) {
    const auto before = pairs[at - 1];
    const auto after = pairs[at + 1];
    const bool isOneForOne = !pairs[at] && before && after && *after == *before + 2;
    if (isOneForOne && isShortened(book[*before + 1]))
      pairs[at] = *before + 1;
  }
}

inline constexpr std::uint32_t kRoomBefore = 8;
inline constexpr std::uint32_t kRoomAfter = 24;

// INFO: Empty when the book doesn't have the sentence, or has it in several places that fit as well.
inline std::vector<Spot> placeOf(const SpellingsSpan sentence, const SpellingsSpan book, const Places& places) {
  std::vector<Spot> best{};
  bool isOnlyOne = true;
  for (const auto start : likelyStarts(sentence, places)) {
    const auto begin = start - std::min(start, kRoomBefore);
    const auto end = std::min(book.size(), start + sentence.size() + kRoomAfter);
    auto spots = sameWords(sentence, book.subspan(begin, end - begin));
    for (auto& spot : spots)
      spot.ours += begin;

    if (spots.size() > best.size()) {
      best = std::move(spots);
      isOnlyOne = true;
    } else if (!spots.empty() && spots.size() == best.size() && spots.front().ours != best.front().ours)
      isOnlyOne = false;
  }

  if (!isOnlyOne || !isSameSentence(best.size(), sentence.size()))
    return {};
  return best;
}

inline Pairs suggestPairs(const conllu::Treebank& bank, const BookWords& book) {
  Spellings ours{};
  for (const auto word : book.words)
    ours.push_back(plainSpelling(word));
  const auto places = placesOf(ours);

  // INFO: Some treebanks have punctuation as words, so theirs is without it, and wordOf says which word each one was.
  Spellings theirs{};
  std::vector<std::uint32_t> wordOf{};
  Pairs found{};
  for (std::size_t sentence = 0; sentence + 1 < bank.sentenceStarts.size(); ++sentence) {
    const auto start = std::uint32_t(theirs.size());
    for (auto word = bank.sentenceStarts[sentence]; word < bank.sentenceStarts[sentence + 1]; ++word)
      if (auto spelling = plainSpelling(bank.words[word].spelling); !spelling.empty()) {
        theirs.push_back(std::move(spelling));
        wordOf.push_back(word);
      }

    found.resize(theirs.size());
    for (const auto spot : placeOf(SpellingsSpan{theirs}.subspan(start), ours, places))
      found[start + spot.theirs] = spot.ours;
  }
  pairGaps(found, theirs, ours);
  pairShortened(found, book.words);

  Pairs out(bank.words.size());
  for (std::size_t at = 0; at < found.size(); ++at)
    out[wordOf[at]] = found[at];
  return out;
}

// INFO: In the order of the book, which need not be the order of the treebank.
inline ForeignAnnotations annotationsFrom(const Pairs& pairs, const BookWords& book) {
  ForeignAnnotations out{};
  for (std::size_t at = 0; at < pairs.size(); ++at)
    if (pairs[at])
      out.annotations.push_back({.word = *pairs[at], .theirs = std::uint32_t(at)});
  std::ranges::stable_sort(out.annotations, {}, &ForeignAnnotation::word);

  for (const auto start : book.sentenceStarts) {
    const auto first = std::ranges::lower_bound(out.annotations, start, {}, &ForeignAnnotation::word);
    out.sentenceStarts.push_back(std::uint32_t(first - out.annotations.begin()));
  }
  return out;
}

} // namespace Sager
