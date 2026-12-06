#pragma once

#include "reading_grammar.hpp"

namespace whitaker::grammar::participle_with_esse {

constexpr bool rule(const ReadingDetail& auxiliary, const ReadingDetail& candidate) {
  using namespace latin;

  const auto& verb = auxiliary.form.grammar;
  const auto& participle = candidate.form.grammar;
  return verb.part == Part::verb && verb.mood == Mood::infinitive && auxiliary.dictionaryWord.part == Part::verb &&
         VerbKind{auxiliary.dictionaryWord.kind.value} == VerbKind::toBe && participle.part == Part::participle &&
         (agreesOrUnset(participle.caseOf, Case::accusative) || agreesOrUnset(participle.caseOf, Case::nominative));
}

inline constexpr Rule enrolled{
    .id = "participle_with_esse",
    .label = "Find a participle with esse",
    .question = "Which participle goes with {}?",
    .anchor = Side::first,
    .scope = Scope::near,
    .direction = Direction::both,
    .linkKind = 8,
    .hint = "Look for esse and a participle. "
            "The participle is accusative, or nominative after a passive such as dicitur.",
    .check = rule,
};

} // namespace whitaker::grammar::participle_with_esse
