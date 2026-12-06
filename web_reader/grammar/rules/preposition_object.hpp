#pragma once

#include "reading_grammar.hpp"

namespace whitaker::grammar::preposition_object {

// NOTE: Dropped the accusative or ablative only guard, on all tested text it only gave regressions.
constexpr bool rule(const ReadingDetail& preposition, const ReadingDetail& object) {
  using namespace latin;

  const auto& first = preposition.form.grammar;
  const auto& second = object.form.grammar;
  return first.part == Part::preposition && nominal(second) && agreesOrUnset(first.caseOf, second.caseOf);
}

inline constexpr Rule enrolled{
    .id = "preposition_object",
    .label = "Find a preposition's object",
    .question = "Which word is the object of {}?",
    .anchor = Side::first,
    .scope = Scope::phrase,
    .direction = Direction::after,
    .linkKind = 5,
    .hint = "The object of a preposition takes the case that preposition governs in this reading.",
    .check = rule,
};

} // namespace whitaker::grammar::preposition_object
