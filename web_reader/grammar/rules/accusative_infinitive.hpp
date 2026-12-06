#pragma once

#include "reading_grammar.hpp"

namespace whitaker::grammar::accusative_infinitive {

constexpr bool rule(const ReadingDetail& subject, const ReadingDetail& predicate) {
  using namespace latin;

  const auto& noun = subject.form.grammar;
  const auto& verb = predicate.form.grammar;
  return nominal(noun) && agreesOrUnset(noun.caseOf, Case::accusative) && verb.part == Part::verb &&
         verb.mood == Mood::infinitive;
}

inline constexpr Rule enrolled{
    .id = "accusative_infinitive",
    .label = "Find an accusative subject",
    .question = "Which word is the subject of {}?",
    .anchor = Side::second,
    .scope = Scope::near,
    .direction = Direction::both,
    .linkKind = 3,
    .hint = "In an accusative-and-infinitive construction, the expressed subject takes the accusative.",
    .check = rule,
};

} // namespace whitaker::grammar::accusative_infinitive
