#pragma once

#include "book.hpp"
#include "conllu.hpp"
#include "line.hpp"
#include "text.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Sager {

struct ForeignAnnotation {
  std::uint32_t word{};
  std::uint32_t theirs{};
};

struct ForeignAnnotations {
  std::vector<ForeignAnnotation> annotations{};
  std::vector<std::uint32_t> sentenceStarts{};
};

inline std::span<const ForeignAnnotation> annotationsAt(const ForeignAnnotations& from, const std::size_t sentence) {
  if (sentence + 1 >= from.sentenceStarts.size())
    return {};

  const auto start = from.sentenceStarts[sentence];
  return std::span{from.annotations}.subspan(start, from.sentenceStarts[sentence + 1] - start);
}

inline std::optional<std::uint32_t> resumesAt(const ForeignAnnotations& from, const std::size_t sentence) {
  if (sentence + 1 >= from.sentenceStarts.size())
    return {};

  const auto next = std::ranges::upper_bound(from.sentenceStarts, from.sentenceStarts[sentence]);
  if (next == from.sentenceStarts.end())
    return {};
  return std::uint32_t(next - from.sentenceStarts.begin() - 1);
}

struct BookWords {
  std::vector<std::string_view> words{};
  std::vector<std::uint32_t> sentenceStarts{};
};

inline BookWords wordsOf(const std::string_view book) {
  BookWords out{.sentenceStarts = {0}};
  for (auto at = sentenceAfter(book, 0); at; at = sentenceAfter(book, *at)) {
    out.sentenceStarts.push_back(std::uint32_t(out.words.size()));
    const auto text = sentenceTextAt(book, *at);
    for (auto word = nextWord(text, 0); word; word = nextWord(text, word->end))
      out.words.push_back(text.substr(word->begin, word->end - word->begin));
  }

  out.sentenceStarts.push_back(std::uint32_t(out.words.size()));
  return out;
}

inline std::string plainSpelling(const std::string_view word) {
  std::string out{};
  for (const char each : withoutMarks(word)) {
    const auto letter = char(each >= 'A' && each <= 'Z' ? each - 'A' + 'a' : each);
    if (letter >= 'a' && letter <= 'z')
      out += letter == 'j' ? 'i' : letter == 'v' ? 'u' : letter;
  }
  return out;
}

inline std::string headwordOf(const whitaker::Result& result, const whitaker::WordIndex word, const std::size_t each) {
  const auto form = whitaker::dictionaryForm(result, word, each);
  const std::string_view text{form.text};
  return plainSpelling(text.substr(0, text.find_first_of(", ")));
}

// NOTE: Tried on Caesar's Gallic War, to see what leaves the fewest readings. That does not show that they are the
//  right ones.
//  25,505 words, 206 of them not in our dictionary. The others are left with:
//                                      one reading   one word, more forms   several words   none
//    grammar only                           13,687                  3,710           7,718    184
//    and the headword                       16,443                  4,108           4,564    184
//    and the kind of word                   17,274                  4,262           3,579    184
//    and both, the kind counts double       18,843                  4,563           1,709    184
//    and the case of the preposition        19,664                  4,561             888    186
//  What agrees for the 19,664 with one reading, by the score returned below:
//    4  grammar, kind of word and headword  17,849
//    3  grammar and kind of word             1,475
//    2  grammar and headword                   279
//    1  only the grammar                        61
inline int agreement(const conllu::Word& theirs, const whitaker::Result& result, const whitaker::WordIndex word,
                     const std::size_t each) {
  const auto& reading = whitaker::readings(result, word)[each];
  if (!conllu::fits(theirs.grammar, reading))
    return 0;

  const bool isKind = conllu::isKind(theirs.kind, reading);
  const bool isHeadword = headwordOf(result, word, each) == plainSpelling(theirs.headword);
  return 1 + isHeadword + 2 * isKind;
}

} // namespace Sager
