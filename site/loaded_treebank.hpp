#pragma once

#include "page_nodes.hpp"

#include <annotations.hpp>
#include <conllu.hpp>
#include <pairing.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Site {

// INFO: Where their edition reads something else than the book, between two words that both have.
struct Difference {
  Place place{};
  std::string before{};
  std::string theirs{};
  std::string ours{};
  std::string after{};
  // INFO: Only the book has it, and in brackets.
  bool isOnlyBracketed{};
};

struct LoadedTreebank {
  std::string name{};
  // NOTE: Every word in bank points into the file, so this can be moved, but not copied.
  std::unique_ptr<const std::string> file{};
  Sager::conllu::Treebank bank{};
  // INFO: Sager counts sentences from 1. The list starts with an empty one, and ends with where the last one stops.
  std::vector<std::uint32_t> bookSentenceStarts{};
  Sager::ForeignAnnotations annotations{};
  std::vector<Difference> differences{};
};

inline bool isPunctuation(const Sager::conllu::Word& word) { return word.kind == "PUNCT"; }

inline void addWord(std::string& to, const std::string_view word) {
  to += to.empty() ? "" : " ";
  to += word;
}

inline Place placeOfWord(const Sager::BookWords& book, const std::uint32_t word) {
  const auto next = std::ranges::upper_bound(book.sentenceStarts, word);
  // INFO: Sager counts sentences from 1, and the page from 0.
  return {.sentence = std::uint32_t(next - book.sentenceStarts.begin() - 2), .word = word - *std::prev(next)};
}

inline bool isInBrackets(const std::string_view bookText, const std::string_view word) {
  const auto at = std::size_t(word.data() - bookText.data());
  const auto before = bookText.substr(0, at);
  const auto line = before.substr(before.rfind('\n') + 1);
  const auto bracket = line.find_last_of("[]");
  return bracket != line.npos && line[bracket] == '[';
}

inline std::string withBrackets(const std::string_view bookText, const std::span<const std::string_view> words) {
  std::string out{};
  bool isIn = false;
  for (const auto word : words) {
    const bool wasIn = std::exchange(isIn, isInBrackets(bookText, word));
    if (wasIn && !isIn)
      out += ']';
    addWord(out, isIn && !wasIn ? "[" + std::string{word} : std::string{word});
  }
  return isIn ? out + ']' : out;
}

inline std::optional<Difference> differenceBetween(const Sager::Pairs& pairs, const Sager::conllu::Treebank& bank,
                                                   const Sager::BookWords& book, const std::string_view bookText,
                                                   const std::uint32_t before, const std::uint32_t after) {
  const auto ourBefore = *pairs[before];
  const auto ourAfter = *pairs[after];
  if (ourAfter <= ourBefore)
    return {};

  std::string theirs{};
  for (auto at = before + 1; at < after; ++at)
    if (!isPunctuation(bank.words[at]))
      addWord(theirs, bank.words[at].spelling);
  const auto between = std::span{book.words}.subspan(ourBefore + 1, ourAfter - ourBefore - 1);

  const bool isNothingBetween = theirs.empty() && between.empty();
  const bool isOnBothSides = !theirs.empty() && !between.empty();
  const bool isWrittenOut = isOnBothSides && std::ranges::all_of(between, Sager::isShortened);
  if (isNothingBetween || isWrittenOut)
    return {};

  const auto isBracketed = [&](const std::string_view word) { return isInBrackets(bookText, word); };
  return Difference{
      .place = placeOfWord(book, ourBefore + 1),
      .before = std::string{book.words[ourBefore]},
      .theirs = theirs,
      .ours = withBrackets(bookText, between),
      .after = std::string{book.words[ourAfter]},
      .isOnlyBracketed = theirs.empty() && std::ranges::all_of(between, isBracketed),
  };
}

inline std::vector<Difference> differencesOf(const Sager::Pairs& pairs, const Sager::conllu::Treebank& bank,
                                             const Sager::BookWords& book, const std::string_view bookText) {
  std::vector<Difference> out{};
  for (std::size_t sentence = 0; sentence + 1 < bank.sentenceStarts.size(); ++sentence) {
    std::optional<std::uint32_t> last{};
    for (auto at = bank.sentenceStarts[sentence]; at < bank.sentenceStarts[sentence + 1]; ++at) {
      if (!pairs[at])
        continue;
      if (last)
        if (auto difference = differenceBetween(pairs, bank, book, bookText, *last, at))
          out.push_back(std::move(*difference));
      last = at;
    }
  }
  return out;
}

inline std::optional<LoadedTreebank> loadTreebank(std::string name, std::string file, const std::string_view bookText) {
  LoadedTreebank out{.name = std::move(name), .file = std::make_unique<const std::string>(std::move(file))};
  out.bank = Sager::conllu::treebankOf(*out.file);
  if (out.bank.words.empty())
    return {};

  auto book = Sager::wordsOf(bookText);
  const auto pairs = Sager::suggestPairs(out.bank, book);
  out.annotations = Sager::annotationsFrom(pairs, book);
  out.differences = differencesOf(pairs, out.bank, book, bookText);
  out.bookSentenceStarts = std::move(book.sentenceStarts);
  return out;
}

} // namespace Site
