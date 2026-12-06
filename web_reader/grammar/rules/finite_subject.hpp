#pragma once

#include "reading_grammar.hpp"

namespace whitaker::grammar::finite_subject {

constexpr bool rule(const ReadingDetail& subject, const ReadingDetail& predicate) {
  using namespace latin;

  const auto& noun = subject.form.grammar;
  const auto& verb = predicate.form.grammar;
  const auto pronounKind =
      subject.dictionaryWord.part == Part::pronoun ? PronounKind{subject.dictionaryWord.kind.value} : PronounKind::any;
  const bool anyPerson = pronounKind == PronounKind::personal || pronounKind == PronounKind::relative;
  const auto person = anyPerson ? Person{} : Person{3};
  return nominal(noun) && finiteVerb(verb) && agreesOrUnset(noun.caseOf, Case::nominative) &&
         agreesOrUnset(noun.number, verb.number) && agreesOrUnset(person, verb.person);
}

inline constexpr Rule enrolled{
    .id = "finite_subject",
    .label = "Find a subject",
    .question = "Which word is the subject of {}?",
    .anchor = Side::second,
    .scope = Scope::clause,
    .direction = Direction::both,
    .linkKind = 2,
    .hint = "Use this for a subject expressed by one word with a finite verb. "
            "Look for a nominative reading that matches the verb in number and person. "
            "Historical infinitives and coordinated subjects need separate checks.",
    .check = rule,
};

} // namespace whitaker::grammar::finite_subject
