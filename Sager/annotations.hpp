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

template <typename Kind> bool isPronoun(const std::string_view theirGrammar, const Kind kind) {
  if (theirGrammar.contains("PronType=Rel"))
    return kind == Kind::relative;
  return theirGrammar.contains("PronType=Int") && (kind == Kind::interrogative || kind == Kind::adjectival);
}

inline bool isPronoun(const std::string_view theirGrammar, const latin::DictionaryWord& entry) {
  if (entry.part == latin::Part::packon)
    return isPronoun(theirGrammar, latin::PackonKind{entry.kind.value});
  return entry.part == latin::Part::pronoun && isPronoun(theirGrammar, latin::PronounKind{entry.kind.value});
}

inline int agreement(const conllu::Word& theirs, const whitaker::Result& result, const whitaker::WordIndex word,
                     const std::size_t each) {
  const auto& reading = whitaker::readings(result, word)[each];
  if (!conllu::fits(theirs.grammar, reading))
    return 0;

  const bool isKind = conllu::isKind(theirs.kind, reading);
  const bool isHeadword = headwordOf(result, word, each) == plainSpelling(theirs.headword);
  const bool isSamePronoun = isPronoun(theirs.grammar, whitaker::detail(result, word, each).dictionaryWord);
  return 1 + isHeadword + 2 * isKind + 4 * isSamePronoun;
}

} // namespace Sager
