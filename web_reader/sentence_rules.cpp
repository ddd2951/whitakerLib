#include "grammar/hints/suggest.hpp"
#include "grammar/rules/enrolled_rules.hpp"
#include "grammar/rules/pair_rule.hpp"

#include <emscripten/bind.h>

#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace whitaker::grammar {
namespace {

using emscripten::val;

std::string name(const Side side) {
  switch (side) {
    case Side::first:
      return "first";
    case Side::second:
      return "second";
  }
  return {};
}

std::string name(const Scope scope) {
  switch (scope) {
    case Scope::near:
      return "near";
    case Scope::phrase:
      return "phrase";
    case Scope::clause:
      return "clause";
  }
  return {};
}

std::string name(const Direction direction) {
  switch (direction) {
    case Direction::both:
      return "both";
    case Direction::after:
      return "after";
    case Direction::before:
      return "before";
  }
  return {};
}

val sentenceRules() {
  auto rules = val::array();
  for (const auto& rule : kRules) {
    auto entry = val::object();
    entry.set("id", std::string(rule.id));
    entry.set("label", std::string(rule.label));
    entry.set("question", std::string(rule.question));
    entry.set("anchor", name(rule.anchor));
    entry.set("scope", name(rule.scope));
    entry.set("direction", name(rule.direction));
    entry.set("linkKind", rule.linkKind);
    entry.set("hint", std::string(rule.hint));
    rules.call<void>("push", entry);
  }
  return rules;
}

bool runSentenceRule(Sentence& sentence, const std::string& id, const unsigned first, const unsigned second) {
  const auto* const rule = findRule(id);
  return rule && applyPairRule(sentence, WordId{first}, WordId{second}, rule->check);
}

val sentenceRulePairs(const Sentence& sentence, const std::string& id, const unsigned first, const unsigned second,
                      const bool firstOnly) {
  auto pairs = val::array();
  const auto* const rule = findRule(id);
  if (!rule || first == second)
    return pairs;
  const WordId firstWord{first};
  const WordId secondWord{second};
  for (std::size_t a = 0; a < readingCount(sentence, firstWord); ++a) {
    const auto from = *cell(sentence, firstWord, a);
    if (disabled(sentence, from))
      continue;
    const auto reading = detail(sentence, firstWord, a);
    for (std::size_t b = 0; b < readingCount(sentence, secondWord); ++b) {
      const auto to = *cell(sentence, secondWord, b);
      if (disabled(sentence, to) || !rule->check(reading, detail(sentence, secondWord, b)))
        continue;
      auto pair = val::array();
      pair.call<void>("push", std::to_underlying(from), std::to_underlying(to));
      pairs.call<void>("push", pair);
      if (firstOnly)
        return pairs;
    }
  }
  return pairs;
}

Side sideNamed(const std::string& name) { return name == "second" ? Side::second : Side::first; }

Scope scopeNamed(const std::string& name) {
  return name == "clause" ? Scope::clause : name == "phrase" ? Scope::phrase : Scope::near;
}

Direction directionNamed(const std::string& name) {
  return name == "after" ? Direction::after : name == "before" ? Direction::before : Direction::both;
}

// NOTE: text keeps the JS rules' strings alive, a Rule only holds views.
Rule ruleFrom(const val& entry, std::deque<std::string>& text) {
  const auto& id = text.emplace_back(entry["id"].as<std::string>());
  if (const auto* const rule = findRule(id))
    return *rule;
  return {.id = id,
          .question = text.emplace_back(entry["question"].as<std::string>()),
          .anchor = sideNamed(entry["anchor"].as<std::string>()),
          .scope = scopeNamed(entry["scope"].as<std::string>()),
          .direction = directionNamed(entry["direction"].as<std::string>())};
}

std::vector<Move> movesFrom(const val& list) {
  std::vector<Move> moves;
  for (const auto& move : emscripten::vecFromJSArray<val>(list))
    moves.push_back(
        {move["id"].as<std::string>(), move["words"][0].as<std::size_t>(), move["words"][1].as<std::size_t>()});
  return moves;
}

auto pairsWith(const Sentence& sentence, const val& jsHasPair) {
  return [&sentence, &jsHasPair](const Rule& rule, const WordId first, const WordId second) {
    if (rule.check)
      return anyLivePair(sentence, first, second, rule.check);
    return jsHasPair(std::string(rule.id), std::to_underlying(first), std::to_underlying(second)).as<bool>();
  };
}

val toJs(const Sentence& sentence, const Rule& rule, const Suggestion& suggestion) {
  auto question = std::string(rule.question);
  if (const auto at = question.find("{}"); at != std::string::npos)
    question.replace(at, 2, spelling(sentence, WordId{suggestion.anchor}));
  auto out = val::object();
  out.set("rule", std::string(rule.id));
  out.set("anchor", suggestion.anchor);
  out.set("answers", val::array(suggestion.answers));
  out.set("inScope", val::array(suggestion.inScope));
  out.set("question", question);
  out.set("outside", std::string(outside(rule.scope)));
  return out;
}

val sentenceSuggestions(const Sentence& sentence, const val& entry, const val& gaps, const unsigned center,
                        const val& moves, const val& jsHasPair) {
  std::deque<std::string> text;
  const auto rule = ruleFrom(entry, text);
  const auto gapList = emscripten::vecFromJSArray<std::string>(gaps);
  const auto moveList = movesFrom(moves);
  const auto pairs = pairsWith(sentence, jsHasPair);
  auto out = val::array();
  for (const auto& suggestion : suggest(sentence, rule, gapList, center, moveList,
                                        [&](const WordId a, const WordId b) { return pairs(rule, a, b); }))
    out.call<void>("push", toJs(sentence, rule, suggestion));
  return out;
}

val sentenceGuide(const Sentence& sentence, const val& entries, const val& gaps, const unsigned center,
                  const val& moves, const val& jsHasPair) {
  std::deque<std::string> text;
  std::vector<Rule> rules;
  for (const auto& entry : emscripten::vecFromJSArray<val>(entries))
    rules.push_back(ruleFrom(entry, text));
  const auto gapList = emscripten::vecFromJSArray<std::string>(gaps);
  const auto guided = guide(sentence, rules, gapList, center, movesFrom(moves), pairsWith(sentence, jsHasPair));
  return guided ? toJs(sentence, rules[guided->rule], guided->suggestion) : val::null();
}

} // namespace
} // namespace whitaker::grammar

EMSCRIPTEN_BINDINGS(sentence_rules) {
  using namespace whitaker::grammar;
  emscripten::function("sentenceRules", &sentenceRules);
  emscripten::function("runSentenceRule", &runSentenceRule);
  emscripten::function("sentenceRulePairs", &sentenceRulePairs);
  emscripten::function("sentenceSuggestions", &sentenceSuggestions);
  emscripten::function("sentenceGuide", &sentenceGuide);
}
