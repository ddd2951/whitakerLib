#pragma once

#include "reading_grammar.hpp"

namespace whitaker::grammar::relative_antecedent {

constexpr bool rule(const ReadingDetail& antecedent, const ReadingDetail& relative) {
  const auto& first = antecedent.form.grammar;
  const auto& second = relative.form.grammar;
  return nominal(first) && relativeWord(relative) && agreesOrUnset(first.number, second.number) &&
         genderAgrees(first.gender, second.gender);
}

inline constexpr Rule enrolled{
    .id = "relative_antecedent",
    .label = "Find what a relative refers to",
    .question = "Which word does {} refer to?",
    .anchor = Side::second,
    .scope = Scope::near,
    .direction = Direction::both,
    .linkKind = 6,
    .hint = "A relative pronoun and its antecedent agree in gender and number. "
            "The relative gets its case from its own clause.",
    .check = rule,
};

} // namespace whitaker::grammar::relative_antecedent
