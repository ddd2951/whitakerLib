#pragma once

#include "grammar.hpp"
#include "text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string_view>
#include <vector>

namespace Sager::conllu {

using namespace latin;

enum Column : std::size_t {
  id,
  form,
  lemma,
  upos,
  xpos,
  feats,
  head,
  deprel,
  deps,
  misc,
  count,
};

using Fields = std::array<std::string_view, Column::count>;

inline std::optional<Fields> fieldsOf(std::string_view line) {
  if (std::ranges::count(line, '\t') + 1 != Column::count)
    return std::nullopt;

  Fields out{};
  for (auto& field : out)
    field = takeUntil(line, '\t');
  return out;
}

struct Word {
  std::string_view spelling{};
  std::string_view headword{};
  std::string_view kind{};
  std::string_view grammar{};
  std::string_view role{};
  std::optional<std::uint32_t> headInSentence{};
};

inline std::optional<std::uint32_t> headIndexOf(std::string_view number) {
  const auto counted = takeNumber(number);
  return counted && *counted > 0 ? std::optional{*counted - 1} : std::nullopt;
}

inline Word wordOf(const Fields& fields) {
  return {
      .spelling = fields[Column::form],
      .headword = fields[Column::lemma],
      .kind = fields[Column::upos],
      .grammar = fields[Column::feats],
      .role = fields[Column::deprel],
      .headInSentence = headIndexOf(fields[Column::head]),
  };
}

struct Treebank {
  std::vector<Word> words{};
  std::vector<std::uint32_t> sentenceStarts{};
};

inline bool isOneWord(const Fields& fields) { return fields[Column::id].find_first_of("-.") == std::string_view::npos; }

inline Treebank treebankOf(std::string_view file) {
  Treebank out{};
  while (!file.empty()) {
    const auto fields = fieldsOf(takeUntil(file, '\n'));
    if (!fields || !isOneWord(*fields))
      continue;

    if (out.words.empty() || (*fields)[Column::id] == "1")
      out.sentenceStarts.push_back(std::uint32_t(out.words.size()));
    out.words.push_back(wordOf(*fields));
  }

  out.sentenceStarts.push_back(std::uint32_t(out.words.size()));
  return out;
}

inline std::optional<std::uint32_t> headOf(const Treebank& bank, const std::uint32_t at) {
  const auto next = std::ranges::upper_bound(bank.sentenceStarts, at);
  const auto start = *std::prev(next);
  const auto head = bank.words[at].headInSentence;
  return head && *head < *next - start ? std::optional{start + *head} : std::nullopt;
}

inline std::string_view prepositionCaseIn(std::string_view codes) {
  while (!codes.empty())
    if (const auto code = takeUntil(codes, '|'); code == "Case=Acc" || code == "Case=Abl")
      return code;
  return {};
}

// INFO: The head can be without a case. Then it is the next accusative or ablative.
inline std::string_view caseWithPreposition(const Treebank& bank, const std::uint32_t at) {
  if (const auto head = headOf(bank, at))
    if (const auto code = prepositionCaseIn(bank.words[*head].grammar); !code.empty())
      return code;

  const auto end = *std::ranges::upper_bound(bank.sentenceStarts, at);
  for (auto next = at + 1; next < end; ++next)
    if (const auto code = prepositionCaseIn(bank.words[next].grammar); !code.empty())
      return code;
  return {};
}

inline Word wordAt(const Treebank& bank, const std::uint32_t at) {
  auto out = bank.words[at];
  if (out.kind == "ADP")
    out.grammar = caseWithPreposition(bank, at);
  return out;
}

template <auto... values> bool isAny(const packed::Reading& reading) { return (is(reading, values) || ...); }

template <Case value> bool isCase(const packed::Reading& reading) {
  const bool isDeclined = isAny<Part::noun, Part::pronoun, Part::adjective, Part::numeral>(reading);
  return isAny<value>(reading) || (isDeclined && isAny<Case::any>(reading));
}

inline bool isGerundive(const packed::Reading& reading) {
  return isAny<Part::participle>(reading) && isAny<Tense::future>(reading) && isAny<Voice::passive>(reading);
}

struct GrammarCode {
  std::string_view code{};
  bool (*fits)(const packed::Reading&){};
};

inline constexpr GrammarCode kGrammarCodes[] = {
    {"Case=Nom", isCase<Case::nominative>},
    {"Case=Voc", isCase<Case::vocative>},
    {"Case=Gen", isCase<Case::genitive>},
    {"Case=Loc", isCase<Case::locative>},
    {"Case=Dat", isCase<Case::dative>},
    {"Case=Abl", isCase<Case::ablative>},
    {"Case=Acc", isCase<Case::accusative>},

    {"Number=Sing", isAny<Number::singular, Number::any>},
    {"Number=Plur", isAny<Number::plural, Number::any>},

    {"Gender=Masc", isAny<Gender::masculine, Gender::common, Gender::any>},
    {"Gender=Fem", isAny<Gender::feminine, Gender::common, Gender::any>},
    {"Gender=Neut", isAny<Gender::neuter, Gender::any>},
    {"Gender=Fem,Masc", isAny<Gender::feminine, Gender::masculine, Gender::common, Gender::any>},
    {"Gender=Fem,Neut", isAny<Gender::feminine, Gender::neuter, Gender::common, Gender::any>},
    {"Gender=Masc,Neut", isAny<Gender::masculine, Gender::neuter, Gender::common, Gender::any>},

    {"Degree=Cmp", isAny<Comparison::comparative>},
    {"Degree=Sup", isAny<Comparison::superlative>},
    {"Degree=Abs", isAny<Comparison::superlative>},

    {"Voice=Act", isAny<Voice::active>},
    {"Voice=Pass", isAny<Voice::passive>},

    {"Person=1", isAny<Person{1}, Person{}>},
    {"Person=2", isAny<Person{2}, Person{}>},
    {"Person=3", isAny<Person{3}, Person{}>},

    {"Tense=Pres", isAny<Tense::present>},
    {"Tense=Past", isAny<Tense::imperfect, Tense::perfect>},
    {"Tense=Fut", isAny<Tense::future, Tense::futurePerfect>},
    {"Tense=Pqp", isAny<Tense::pluperfect>},

    {"Aspect=Imp", isAny<Tense::present, Tense::imperfect, Tense::future>},
    {"Aspect=Perf", isAny<Tense::perfect, Tense::pluperfect, Tense::futurePerfect>},

    {"Mood=Ind", isAny<Mood::indicative>},
    {"Mood=Sub", isAny<Mood::subjunctive>},
    {"Mood=Imp", isAny<Mood::imperative>},

    {"VerbForm=Inf", isAny<Mood::infinitive>},
    {"VerbForm=Part", isAny<Part::participle>},
    {"VerbForm=Sup", isAny<Part::supine>},

    // NOTE: Whitaker has the gerundive and the gerund as one. In his own words:
    //  "FUT PASSIVE PPL, often used as gerund or gerundive"
    {"VerbForm=Gdv", isGerundive},
    {"VerbForm=Ger", isGerundive},
};

inline constexpr GrammarCode kKinds[] = {
    {"NOUN", isAny<Part::noun>},
    {"PROPN", isAny<Part::noun, Part::adjective>},
    {"PRON", isAny<Part::pronoun, Part::packon, Part::adjective>},
    {"DET", isAny<Part::pronoun, Part::packon, Part::adjective>},
    {"ADJ", isAny<Part::adjective>},
    {"NUM", isAny<Part::numeral>},

    {"VERB", isAny<Part::verb, Part::participle, Part::supine>},
    {"AUX", isAny<Part::verb, Part::participle, Part::supine>},

    {"ADV", isAny<Part::adverb>},
    {"ADP", isAny<Part::preposition>},
    {"CCONJ", isAny<Part::conjunction>},
    {"SCONJ", isAny<Part::conjunction>},
    {"INTJ", isAny<Part::interjection>},
};

inline bool isKind(const std::string_view kind, const packed::Reading& reading) {
  const auto* const known = std::ranges::find(kKinds, kind, &GrammarCode::code);
  return known != std::end(kKinds) && known->fits(reading);
}

inline bool fits(std::string_view codes, const packed::Reading& reading) {
  while (!codes.empty()) {
    const auto* const known = std::ranges::find(kGrammarCodes, takeUntil(codes, '|'), &GrammarCode::code);
    if (known != std::end(kGrammarCodes) && !known->fits(reading))
      return false;
  }
  return true;
}

struct Role {
  std::string_view code{};
  std::string_view name{};
};

inline constexpr Role kRoles[] = {
    {"acl", "adnominal clause"},
    {"acl:relcl", "relative clause modifier"},
    {"advcl", "adverbial clause modifier"},
    {"advcl:relcl", "adverbial relative clause modifier"},
    {"advmod", "adverbial modifier"},
    {"advmod:emph", "emphasizing word, intensifier"},
    {"advmod:lmod", "locative adverbial modifier"},
    {"amod", "adjectival modifier"},
    {"appos", "appositional modifier"},
    {"aux", "auxiliary"},
    {"aux:pass", "passive auxiliary"},
    {"case", "case marking"},
    {"cc", "coordinating conjunction"},
    {"ccomp", "clausal complement"},
    {"conj", "conjunct"},
    {"cop", "copula"},
    {"csubj", "clausal subject"},
    {"csubj:outer", "outer clause clausal subject"},
    {"csubj:pass", "clausal passive subject"},
    {"dep", "unspecified dependency"},
    {"det", "determiner"},
    {"det:numgov", "pronominal quantifier governing the case of the noun"},
    {"discourse", "discourse element"},
    {"dislocated", "dislocated elements"},
    {"fixed", "fixed multiword expression"},
    {"flat", "flat expression"},
    {"flat:foreign", "foreign words"},
    {"flat:name", "part of the name"},
    {"iobj", "indirect object"},
    {"mark", "marker"},
    {"nmod", "nominal modifier"},
    {"nsubj", "nominal subject"},
    {"nsubj:outer", "outer clause nominal subject"},
    {"nsubj:pass", "passive nominal subject"},
    {"nummod", "numeric modifier"},
    {"obj", "object"},
    {"obl", "oblique nominal"},
    {"obl:agent", "oblique agent in passive construction"},
    {"obl:arg", "oblique argument"},
    {"obl:lmod", "locative modifier"},
    {"obl:tmod", "temporal modifier"},
    {"orphan", "orphan"},
    {"parataxis", "parataxis"},
    {"punct", "punctuation"},
    {"reparandum", "overridden disfluency"},
    {"root", "root"},
    {"vocative", "vocative"},
    {"xcomp", "open clausal complement"},
};

inline std::string_view nameOfRole(const std::string_view code) {
  for (const auto each : {code, code.substr(0, code.find(':'))})
    if (const auto* const role = std::ranges::find(kRoles, each, &Role::code); role != std::end(kRoles))
      return role->name;
  return code;
}

} // namespace Sager::conllu
