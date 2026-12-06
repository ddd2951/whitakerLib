#pragma once

#include "scope.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace whitaker::grammar {

struct Move {
  std::string rule{};
  std::size_t first{};
  std::size_t second{};
};

struct Suggestion {
  std::size_t anchor{};
  std::vector<std::size_t> answers{};
  std::vector<std::size_t> inScope{};
};

constexpr std::pair<std::size_t, std::size_t> ordered(const Rule& rule, const std::size_t anchor,
                                                      const std::size_t answer) {
  return rule.anchor == Side::second ? std::pair{answer, anchor} : std::pair{anchor, answer};
}

template <typename HasPair>
std::vector<Suggestion> suggest(const Sentence& sentence, const Rule& rule, const std::span<const std::string> gaps,
                                const std::size_t center, const std::span<const Move> moves, HasPair hasPair) {
  const auto size = wordCount(sentence);
  std::vector<Suggestion> suggestions;
  if (size == 0 || gaps.size() != size)
    return suggestions;
  const auto clauses = rule.scope == Scope::clause ? clauseStarts(sentence, gaps) : std::vector<std::size_t>{};
  for (std::size_t i = 0; i < size; ++i) {
    const auto anchor = (center + i) % size;
    const bool answered = std::ranges::any_of(moves, [&](const Move& move) {
      return move.rule == rule.id && (rule.anchor == Side::second ? move.second : move.first) == anchor;
    });
    if (answered)
      continue;
    Suggestion suggestion{.anchor = anchor, .inScope = inScope(rule, gaps, clauses, anchor)};
    for (const auto answer : suggestion.inScope) {
      const auto [first, second] = ordered(rule, anchor, answer);
      const bool taken = std::ranges::any_of(moves, [&](const Move& move) {
        return move.rule == rule.id && (rule.anchor == Side::second ? move.first : move.second) == answer;
      });
      if (answer != anchor && !taken && hasPair(WordId{first}, WordId{second}))
        suggestion.answers.push_back(answer);
    }
    if (!suggestion.answers.empty())
      suggestions.push_back(std::move(suggestion));
  }
  return suggestions;
}

struct Guided {
  std::size_t rule{};
  Suggestion suggestion{};
};

// NOTE: A lone answer only when sure, else it looked sure when it wasn't.
template <typename HasPair>
std::optional<Guided> guide(const Sentence& sentence, const std::span<const Rule> rules,
                            const std::span<const std::string> gaps, const std::size_t center,
                            const std::span<const Move> moves, HasPair hasPair) {
  std::optional<Guided> first;
  for (std::size_t r = 0; r < rules.size(); ++r) {
    const auto pairs = [&](const WordId a, const WordId b) { return hasPair(rules[r], a, b); };
    auto suggestions = suggest(sentence, rules[r], gaps, center, moves, pairs);
    const auto sure = [&](const Suggestion& one) {
      return one.answers.size() == 1 && std::ranges::none_of(suggestions, [&](const Suggestion& other) {
               return &other != &one && (other.anchor == one.answers.front() ||
                                         std::ranges::contains(other.answers, one.answers.front()) ||
                                         std::ranges::contains(other.answers, one.anchor));
             });
    };
    for (auto& suggestion : suggestions)
      if (sure(suggestion))
        return Guided{r, std::move(suggestion)};
    if (!first)
      for (auto& suggestion : suggestions)
        if (suggestion.answers.size() > 1) {
          first = Guided{r, std::move(suggestion)};
          break;
        }
  }
  return first;
}

} // namespace whitaker::grammar
