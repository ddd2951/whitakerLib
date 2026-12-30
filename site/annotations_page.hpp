#pragma once

#include "boxes.hpp"
#include "buttons_and_menus.hpp"
#include "screen.hpp"

#include <annotations.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Site {

// INFO: Sentences in a row that all have an annotation, counted from 1. The last one is part of it.
struct Stretch {
  std::uint32_t first{};
  std::uint32_t last{};
};

inline std::vector<Stretch> stretchesOf(const Sager::ForeignAnnotations& annotations) {
  std::vector<Stretch> out{};
  for (std::uint32_t sentence = 1; sentence + 1 < annotations.sentenceStarts.size(); ++sentence) {
    if (annotationsAt(annotations, sentence).empty())
      continue;
    if (!out.empty() && out.back().last + 1 == sentence)
      out.back().last = sentence;
    else
      out.push_back({.first = sentence, .last = sentence});
  }
  return out;
}

inline void track(Page& page, const std::uint32_t parent, const Screen& screen, const std::uint32_t at) {
  const auto& treebank = screen.treebanks[at];
  const auto stretches = stretchesOf(treebank.annotations);
  const auto inBook = std::uint32_t(treebank.bookSentenceStarts.size() - 2);
  std::uint32_t covered = 0;
  for (const auto [first, last] : stretches)
    covered += last - first + 1;

  const auto row = box(page, parent, stylesOf(Style::siteTrack));
  const auto about = box(page, row, {});
  textLine(page, about, treebank.name);
  textLine(page, about, std::to_string(covered) + " of " + std::to_string(inBook) + " sentences", stylesOf(Style::dim));
  button(page, about, buttons::removeTreebank(at));

  const auto book = box(page, row, {});
  for (const auto [first, last] : stretches)
    page.bars.push_back({.within = book, .from = first - 1, .to = last, .width = inBook});
}

inline void readingOf(Page& page, const std::uint32_t parent, const Difference& difference,
                      const std::string_view word) {
  const auto at = box(page, parent, {});
  span(page, at, difference.before + ' ', stylesOf(Style::dim));
  span(page, at, word.empty() ? "\u2013" : word);
  span(page, at, ' ' + difference.after, stylesOf(Style::dim));
}

struct Repeated {
  std::string_view theirs{};
  std::string_view ours{};
  std::size_t times{};
  std::uint32_t first{};
  std::uint32_t last{};
};

inline constexpr std::size_t kOften = 5;

inline std::vector<Repeated> oftenIn(const std::vector<const Difference*>& all) {
  std::map<std::pair<std::string_view, std::string_view>, Repeated> repeated{};
  for (const auto* const each : all) {
    if (each->isOnlyBracketed)
      continue;
    const auto sentence = each->place.sentence + 1;
    const Repeated once{.theirs = each->theirs, .ours = each->ours, .first = sentence};
    auto& same = repeated.try_emplace({each->theirs, each->ours}, once).first->second;
    ++same.times;
    same.last = sentence;
  }

  std::vector<Repeated> out{};
  for (const auto& [words, same] : repeated)
    if (same.times >= kOften)
      out.push_back(same);
  std::ranges::stable_sort(out, std::greater{}, &Repeated::times);
  return out;
}

inline void whatHappened(Page& page, const std::uint32_t parent, const std::vector<const Difference*>& all) {
  if (const auto bracketed = std::ranges::count_if(all, &Difference::isOnlyBracketed); bracketed > 0)
    textLine(page, parent,
             std::to_string(bracketed) + " times: your book has it in [brackets], and the file leaves it out.");

  const auto orNothing = [](const std::string_view words) { return std::string{words.empty() ? "nothing" : words}; };
  for (const auto& [theirs, ours, times, first, last] : oftenIn(all))
    textLine(page, parent,
             std::to_string(times) + " times: the file has " + orNothing(theirs) + ", and your book has " +
                 orNothing(ours) + ". From sentence " + std::to_string(first) + " to " + std::to_string(last) + ".");
}

inline void allDifferences(Page& page, const std::uint32_t parent, const Screen& screen) {
  std::vector<const Difference*> all{};
  for (const auto& treebank : screen.treebanks)
    for (const auto& difference : treebank.differences)
      all.push_back(&difference);
  if (all.empty())
    return;
  std::ranges::stable_sort(all, {}, &Difference::place);

  textLine(page, parent, "Where they differ from your book: " + std::to_string(all.size()), stylesOf(Style::name));
  whatHappened(page, parent, all);
  const auto at = box(page, parent, stylesOf(Style::siteDifferences));
  for (const auto head : {"Sentence", "In the file", "In your book"})
    textLine(page, at, head, stylesOf(Style::dim));
  for (const auto* const each : all) {
    button(page, at, buttons::goToPlace(each->place, std::to_string(each->place.sentence + 1)));
    readingOf(page, at, *each, each->theirs);
    readingOf(page, at, *each, each->ours);
  }
}

inline void annotationsPage(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto at = box(page, parent, stylesOf(Style::siteTracks));
  const auto head = box(page, at, stylesOf(Style::head));
  span(page, head, "Annotations of " + std::string{titleOf(bookOf(screen).text)});
  button(page, head, buttons::kCloseAnnotations);

  for (std::uint32_t each = 0; each < screen.treebanks.size(); ++each)
    track(page, at, screen, each);

  textLine(page, at, "Add a .conllu file");
  filePicker(page, at, screen);
  const bool isLost = !screen.treebanks.empty() && !screen.areTreebanksKept;
  textLine(page, at,
           isLost ? "Could not save the files in this browser. Add them again on your next visit."
                  : "Annotations are not part of your saved book. This browser remembers the files, but they can be "
                    "lost, so keep your own copies.",
           stylesOf(Style::dim));
  allDifferences(page, at, screen);
}

} // namespace Site
