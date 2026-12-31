#pragma once

#include "buttons_and_menus.hpp"
#include "choices.hpp"
#include "loaded_treebank.hpp"
#include "page_nodes.hpp"
#include "screen.hpp"
#include "solve.hpp"

#include <sager.hpp>
#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Site {

struct MatchedEntry {
  Entry entry{};
  std::vector<std::string> forms{};
};

// INFO: For Whitaker both are one form, but their file says which it is.
inline std::string_view gerundLabel(const std::string_view grammar) {
  return grammar.contains("VerbForm=Ger") ? " (gerund)" : grammar.contains("VerbForm=Gdv") ? " (gerundive)" : "";
}

inline std::vector<MatchedEntry> matchedEntries(const Sager::conllu::Word& theirs) {
  constexpr whitaker::WordIndex word{0};
  whitaker::Result result{};
  if (whitaker::append(result, theirs.spelling, whitaker::Marks::folded) != whitaker::Status::ok)
    return {};

  std::vector<MatchedEntry> out{};
  int best = 1;
  for (std::size_t each = 0; each < whitaker::readingCount(result, word); ++each) {
    const int score = Sager::agreement(theirs, result, word, each);
    if (score < best)
      continue;
    if (score > best)
      out.clear();
    best = score;

    const auto detail = whitaker::detail(result, word, each);
    const Entry entry{.title = titleOfReading(result, word, each, detail.dictionaryWord), .meaning = detail.meaning};
    const auto [first, rest] = formOf(detail.form.grammar);
    const auto form = first + (rest.empty() ? "" : " " + rest) + std::string{gerundLabel(theirs.grammar)};

    auto same = std::ranges::find(out, entry, &MatchedEntry::entry);
    if (same == out.end())
      same = out.insert(out.end(), {.entry = entry});
    if (!std::ranges::contains(same->forms, form))
      same->forms.push_back(form);
  }
  return out;
}

// INFO: Where their file says nothing, it has a _.
inline std::string theirReading(const Sager::conllu::Word& theirs) {
  std::string out = std::string{theirs.headword} + ", " + std::string{theirs.kind};
  auto grammar = theirs.grammar;
  if (grammar.empty() || grammar == "_")
    return out;

  out += ',';
  while (!grammar.empty()) {
    const auto code = Sager::takeUntil(grammar, '|');
    const auto equals = code.find('=');
    const auto value = code.substr(equals + 1);
    out += " " + std::string{value == "Yes" ? code.substr(0, equals) : value};
  }
  return out;
}

inline std::string roleText(const Sager::conllu::Treebank& bank, const std::uint32_t theirs) {
  std::string out{Sager::conllu::nameOfRole(bank.words[theirs].role)};
  if (const auto head = headOf(bank, theirs))
    out += " of " + std::string{bank.words[*head].spelling};
  return out;
}

inline std::string dependentsText(const Sager::conllu::Treebank& bank,
                                  const std::span<const Sager::ForeignAnnotation> sentence,
                                  const std::uint32_t theirs) {
  std::string out{};
  for (const auto& other : sentence) {
    if (headOf(bank, other.theirs) != theirs)
      continue;
    const auto& word = bank.words[other.theirs];
    out += (out.empty() ? "" : ", ") + std::string{word.spelling} + " (" +
           std::string{Sager::conllu::nameOfRole(word.role)} + ")";
  }
  return out;
}

inline void wordAnnotation(Page& page, const std::uint32_t parent, const LoadedTreebank& treebank,
                           const std::span<const Sager::ForeignAnnotation> sentence, const std::uint32_t theirs) {
  const auto& bank = treebank.bank;
  const auto dim = stylesOf(Style::dim);
  textLine(page, parent, bank.words[theirs].spelling, stylesOf(Style::head));
  textLine(page, parent, "Annotations give you:", stylesOf(Style::head));
  textLine(page, parent, theirReading(bank.words[theirs]));
  textLine(page, parent, roleText(bank, theirs));
  if (const auto dependents = dependentsText(bank, sentence, theirs); !dependents.empty())
    textLine(page, parent, "With it: " + dependents);
  textLine(page, parent, "From " + treebank.name, dim);

  const auto matched = matchedEntries(Sager::conllu::wordAt(bank, theirs));
  if (matched.empty())
    return textLine(page, parent, "whitakerLib gives no match.", dim);

  textLine(page, parent, "Matches whitakerLib gives:", stylesOf(Style::head));
  const MatchedEntry* above = nullptr;
  for (const auto& match : matched) {
    const bool isOnlyAnotherMeaning =
        above != nullptr && above->entry.title == match.entry.title && above->forms == match.forms;
    if (!isOnlyAnotherMeaning) {
      textLine(page, parent, match.entry.title, stylesOf(Style::name));
      for (const auto& form : match.forms)
        textLine(page, parent, form);
    }
    textLine(page, parent, match.entry.meaning, dim);
    above = &match;
  }
}

inline void annotationsTab(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto dim = stylesOf(Style::dim);
  if (screen.treebanks.empty())
    return textLine(page, parent, "Add a file with annotations in the menu on the left, to see them here.", dim);

  if (pickedWord(screen) == nullptr)
    return textLine(page, parent, "Click a word to see its annotations.", dim);

  // INFO: The page counts sentences from 0, and Sager from 1.
  const auto place = screen.solving.pickedPlace;
  const auto number = place.sentence + 1;
  bool hasSentence = false;
  bool hasWord = false;
  std::optional<std::uint32_t> next{};
  for (const auto& treebank : screen.treebanks) {
    const auto sentence = annotationsAt(treebank.annotations, number);
    if (sentence.empty()) {
      if (const auto resumes = resumesAt(treebank.annotations, number))
        next = std::min(*resumes, next.value_or(*resumes));
      continue;
    }

    hasSentence = true;
    const auto word = treebank.bookSentenceStarts[number] + place.word;
    const auto ofWord = std::ranges::equal_range(sentence, word, {}, &Sager::ForeignAnnotation::word);
    if (ofWord.empty())
      continue;

    hasWord = true;
    for (const auto& each : ofWord)
      wordAnnotation(page, parent, treebank, sentence, each.theirs);
  }
  if (hasWord)
    return;

  if (hasSentence)
    return textLine(page, parent, "Your files have nothing for this word.", dim);
  textLine(page, parent, "Your files have nothing for this sentence.", dim);
  if (next)
    button(page, parent, buttons::goToSentence(*next, "Go on at " + std::to_string(*next)));
}

} // namespace Site
