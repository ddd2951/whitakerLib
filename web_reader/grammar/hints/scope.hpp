#pragma once

#include "../rules/reading_grammar.hpp"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace whitaker::grammar {

inline constexpr std::size_t kNearWords = 5;

constexpr std::string_view outside(const Scope scope) {
  switch (scope) {
    case Scope::near:
      return "Look nearer to the marked word.";
    case Scope::phrase:
      return "Look in the phrase around the marked word, with no punctuation between.";
    case Scope::clause:
      return "Look inside the clause around the marked word.";
  }
  return {};
}

inline bool anyLive(const Sentence& sentence, const WordId word, bool (*const test)(const ReadingDetail&)) {
  for (std::size_t r = 0; r < readingCount(sentence, word); ++r)
    if (!disabled(sentence, *cell(sentence, word, r)) && test(detail(sentence, word, r)))
      return true;
  return false;
}

inline bool everyLive(const Sentence& sentence, const WordId word, bool (*const test)(const ReadingDetail&)) {
  bool any = false;
  for (std::size_t r = 0; r < readingCount(sentence, word); ++r) {
    if (disabled(sentence, *cell(sentence, word, r)))
      continue;
    if (!test(detail(sentence, word, r)))
      return false;
    any = true;
  }
  return any;
}

constexpr bool marked(const std::string_view gap, const std::string_view marks) {
  return gap.find_first_of(marks) != std::string_view::npos;
}

// NOTE: A guess, each branch from a sentence it once got wrong.
inline std::vector<std::size_t> clauseStarts(const Sentence& sentence, const std::span<const std::string> gaps) {
  std::vector<std::size_t> starts(gaps.size());
  std::size_t first = 0;
  bool hasVerb = false;
  bool inRelative = false;
  std::size_t outer = 0;
  bool outerHasVerb = false;
  for (std::size_t word = 0; word < gaps.size(); ++word) {
    const bool relative = anyLive(sentence, WordId{word}, relativeWord);
    const bool verb = !relative && everyLive(sentence, WordId{word}, [](const ReadingDetail& reading) {
      return finiteVerb(reading.form.grammar);
    });
    const bool resumes = inRelative && hasVerb && (marked(gaps[word], ",") || verb);
    if (relative) {
      if (!inRelative) {
        outer = first;
        outerHasVerb = hasVerb;
      }
      first = word;
      hasVerb = false;
      inRelative = true;
    } else if (resumes) {
      first = outer;
      hasVerb = outerHasVerb;
      inRelative = false;
    } else if (marked(gaps[word], ";:") || (marked(gaps[word], ",") && hasVerb)) {
      first = word;
      hasVerb = false;
      inRelative = false;
    }
    hasVerb = hasVerb || verb;
    starts[word] = first;
  }
  return starts;
}

inline std::vector<std::size_t> nearWords(const std::size_t size, const std::size_t word) {
  std::vector<std::size_t> words{word};
  for (std::size_t step = 1; step <= kNearWords; ++step) {
    if (word + step < size)
      words.push_back(word + step);
    if (step <= word)
      words.push_back(word - step);
  }
  return words;
}

inline std::vector<std::size_t> inScope(const Rule& rule, const std::span<const std::string> gaps,
                                        const std::span<const std::size_t> clauses, const std::size_t anchor) {
  std::vector<std::size_t> words;
  if (rule.scope == Scope::clause) {
    for (std::size_t word = 0; word < clauses.size(); ++word)
      if (clauses[word] == clauses[anchor])
        words.push_back(word);
  } else {
    for (const auto word : nearWords(gaps.size(), anchor)) {
      bool split = false;
      for (auto between = std::min(word, anchor) + 1; rule.scope == Scope::phrase && between <= std::max(word, anchor);
           ++between)
        split = split || marked(gaps[between], ",;:.?!");
      if (!split)
        words.push_back(word);
    }
  }
  std::erase_if(words, [&](const std::size_t word) {
    return (rule.direction == Direction::after && word < anchor) ||
           (rule.direction == Direction::before && word > anchor);
  });
  return words;
}

} // namespace whitaker::grammar
