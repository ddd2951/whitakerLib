#pragma once

#include "reading_grammar.hpp"

namespace whitaker::grammar::compound_with_sum {

constexpr bool rule(const ReadingDetail& auxiliary, const ReadingDetail& candidate) {
  using namespace latin;

  const auto& verb = auxiliary.form.grammar;
  const auto& participle = candidate.form.grammar;
  return finiteVerb(verb) && auxiliary.dictionaryWord.part == Part::verb &&
         VerbKind{auxiliary.dictionaryWord.kind.value} == VerbKind::toBe && participle.part == Part::participle &&
         agreesOrUnset(participle.caseOf, Case::nominative) && agreesOrUnset(participle.number, verb.number);
}

inline constexpr Rule enrolled{
    .id = "compound_with_sum",
    .label = "Find a compound verb",
    .question = "Which word goes with {} to make one verb?",
    .anchor = Side::first,
    .scope = Scope::near,
    .direction = Direction::both,
    .linkKind = 1,
    .hint = "Look for a finite form of sum and a participle. The participle is nominative and agrees in number.",
    .check = rule,
};

} // namespace whitaker::grammar::compound_with_sum
