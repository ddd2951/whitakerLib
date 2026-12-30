#pragma once

#include "../src/marks.hpp"
#include "text.hpp"
#include "world.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>

namespace Sager {

using Numbers = ShortList<kMostOfOneWord>;

inline std::optional<Numbers> numbersIn(std::string_view line) {
  Numbers out{};
  while (const auto number = takeNumber(line))
    if (!out.add(*number))
      return std::nullopt;
  return line.empty() ? std::optional{out} : std::nullopt;
}

inline bool findWords(Passage& out, const std::string_view text) {
  out.text = text;
  out.words.clear();
  out.bits.clear();
  whitaker::clear(out.result);

  const auto spelling = [&](const PassageWord& word) { return text.substr(word.at, word.size); };
  for (auto at = nextWord(text, 0); at; at = nextWord(text, at->end)) {
    if (out.words.size() == kMostWords)
      return false;

    PassageWord word{.at = std::uint16_t(at->begin), .size = std::uint16_t(at->end - at->begin)};
    for (auto& other : out.words | std::views::reverse)
      if (isSameIgnoringAsciiCase(spelling(word), spelling(other))) {
        other.number = std::max<std::uint16_t>(other.number, 1);
        word.number = std::uint16_t(other.number + 1);
        break;
      }

    out.words.push_back(word);
  }

  return true;
}

inline bool hasMarks(const std::string_view word) {
  return std::ranges::any_of(word, [](const char each) { return static_cast<unsigned char>(each) > 127; });
}

inline std::string withoutMarks(const std::string_view word) {
  if (!hasMarks(word))
    return std::string{word};

  char plain[whitaker::kMaxWordLength]{};
  const auto size = whitaker::marks::fold(word, plain);
  return std::string{size ? std::string_view{plain, *size} : word};
}

inline bool isSameWithoutMarks(const std::string_view a, const std::string_view b) {
  return isSameIgnoringAsciiCase(withoutMarks(a), withoutMarks(b));
}

inline std::optional<std::uint16_t> wordNamed(const Passage& passage, const std::string_view name,
                                              const std::optional<std::uint32_t> number) {
  for (const auto isSame : {isSameIgnoringAsciiCase, isSameWithoutMarks}) {
    std::optional<std::uint16_t> found{};
    std::size_t seen = 0;

    for (std::uint16_t word = 0; word < passage.words.size(); ++word) {
      if (!isSame(name, spellingOf(passage, word)))
        continue;

      if (++seen == number)
        return word;
      found = word;
    }

    if (seen != 0)
      return !number && seen == 1 ? found : std::nullopt;
  }

  return std::nullopt;
}

inline std::optional<std::uint16_t> takeWord(const Passage& passage, std::string_view& line) {
  if (const auto place = takeNumber(line))
    return *place < passage.words.size() ? std::optional{std::uint16_t(*place)} : std::nullopt;
  const auto [name, rest] = nameAndRest(line);
  line = rest;
  return wordNamed(passage, name, takeNumber(line));
}

// INFO: Gallia Gaul, or qui 2 who. After a word that stands there once a number is part of the text: Belgae 3 tribes.
inline std::optional<Gloss> glossIn(const Passage& passage, std::string_view line) {
  const auto [name, rest] = nameAndRest(line);
  if (const auto only = wordNamed(passage, name, std::nullopt))
    return Gloss{.word = *only, .text = rest};
  const auto word = takeWord(passage, line);
  return word ? std::optional{Gloss{.word = *word, .text = line}} : std::nullopt;
}

inline std::optional<ArcLink> tieIn(const Passage& passage, std::string_view line) {
  const auto first = takeWord(passage, line);
  const auto second = first ? takeWord(passage, line) : std::nullopt;
  if (!second || (line != "over" && line != "under"))
    return std::nullopt;
  return ArcLink{.first = *first, .second = *second, .isUnder = line == "under"};
}

inline std::optional<NamedWords> namedWordsIn(const Passage& passage, std::string_view line) {
  NamedWords out{};
  while (!line.empty()) {
    const auto word = takeWord(passage, line);
    if (!word || !out.add(*word))
      return std::nullopt;
  }
  return out;
}

} // namespace Sager
