#pragma once

#include "screen.hpp"

#include <sager.hpp>
#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Site {

// INFO: In a book a / that stands alone is a new verse, and // a new paragraph.
inline std::string withBreaks(const std::string_view text, const std::size_t begin, const std::size_t end) {
  std::string out{};
  for (auto at = begin; at < end;) {
    const auto afterSlashes = std::min(text.find_first_not_of('/', at), text.size());
    const auto slashes = afterSlashes - at;
    const bool standsAlone =
        (at == 0 || text[at - 1] == ' ') && (afterSlashes == text.size() || text[afterSlashes] == ' ');
    if (!standsAlone || slashes == 0 || slashes > 2) {
      out += text[at++];
      continue;
    }

    out.resize(out.find_last_not_of(' ') + 1);
    out += slashes == 2 ? "\n\n" : "\n";
    at = afterSlashes + 1;
  }
  return out;
}

inline TextWord textWordOf(const Sager::Passage& passage, const std::size_t word, const std::string_view gloss) {
  return {.spelling = std::string{Sager::spellingOf(passage, word)},
          .name = Sager::nameOfWord(passage, word),
          .gloss = std::string{gloss}};
}

inline TextSentence sentenceStartingAt(Screen& screen, const std::size_t at) {
  const auto& [passage, glosses, skips, endsParagraph] = Sager::sentenceAt(bookOf(screen), screen.session, at);
  const auto text = Sager::textOf(passage);

  TextSentence out{};
  std::size_t lastWordEnd = 0;
  for (std::size_t each = 0; each < passage.words.size(); ++each) {
    const auto& word = passage.words[each];
    out.between.push_back(withBreaks(text, lastWordEnd, word.at));
    out.words.push_back(textWordOf(passage, each, glosses[each]));
    lastWordEnd = std::size_t{word.at} + word.size;
  }

  auto ending = withBreaks(text, lastWordEnd, text.size());
  if (endsParagraph)
    ending += "\n\n";
  else if (!ending.ends_with('\n'))
    ending += ' ';
  out.between.push_back(std::move(ending));
  return out;
}

inline bool isKnown(whitaker::Result& lookup, const std::string_view word) {
  return whitaker::analyze(lookup, word, whitaker::Marks::folded) == whitaker::Status::ok &&
         !whitaker::readings(lookup).empty();
}

inline void findKnown(std::vector<TextSentence>& sentences) {
  whitaker::Result lookup{};
  std::unordered_map<std::string_view, bool> knownSpellings{};
  for (auto& sentence : sentences)
    for (auto& word : sentence.words) {
      const auto [found, isNew] = knownSpellings.try_emplace(word.spelling);
      if (isNew)
        found->second = isKnown(lookup, word.spelling);
      word.isKnown = found->second;
    }
}

inline bool showBook(Screen& screen) {
  const std::string_view book = bookOf(screen).text;
  std::vector<TextSentence> sentences{};
  for (auto at = Sager::sentenceAfter(book, 0); at; at = Sager::sentenceAfter(book, *at))
    sentences.push_back(sentenceStartingAt(screen, *at));

  const auto hasWords = [](const TextSentence& sentence) { return !sentence.words.empty(); };
  if (std::ranges::none_of(sentences, hasWords))
    return false;

  findKnown(sentences);
  screen.sentences = std::move(sentences);
  screen.closedParagraphs.clear();
  return true;
}

template <typename AScreen> auto* sentenceIfShown(AScreen& screen, const std::uint32_t sentence) {
  return sentence < screen.sentences.size() ? &screen.sentences[sentence] : nullptr;
}

inline bool isPlain(const TextWord& word) { return word.isKnown && word.gloss.empty(); }

// INFO: Plain words that follow each other are one piece of text on the page, and a press in it says how many bytes
//  into the piece it is.
struct InPiece {
  Place place{};
  std::size_t begin{};
  std::size_t end{};
};

template <typename Is> std::optional<InPiece> findInPiece(const Screen& screen, const Place first, const Is& isIt) {
  InPiece word{.place = first};
  auto& [sentence, at] = word.place;
  while (const auto* const text = sentenceIfShown(screen, sentence)) {
    for (; at < text->words.size(); ++at) {
      word.end = word.begin + text->words[at].spelling.size();
      if (isIt(word))
        return word;
      word.begin = word.end + text->between[at + 1].size();
    }
    ++sentence;
    at = 0;
    if (const auto* const next = sentenceIfShown(screen, sentence))
      word.begin += next->between[0].size();
  }
  return std::nullopt;
}

inline std::optional<Place> placeIn(const Screen& screen, const Place first, const std::size_t byte) {
  const auto word = findInPiece(screen, first, [&](const InPiece& each) { return byte <= each.end; });
  return word ? std::optional{word->place} : std::nullopt;
}

inline std::size_t bytesTo(const Screen& screen, const Place first, const Place place) {
  const auto word = findInPiece(screen, first, [&](const InPiece& each) { return each.place >= place; });
  return word ? word->begin : 0;
}

// TODO: Simple counter right now, nothing smart yet.
inline bool readTo(Screen& screen, const std::uint32_t sentence) {
  const auto sentences = screen.sentences.size();
  const auto percent = sentences == 0 ? 0 : std::uint32_t((std::size_t{sentence} + 1) * 100 / sentences);
  return std::exchange(screen.percentRead, percent) != percent;
}

} // namespace Site
