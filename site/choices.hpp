#pragma once

#include "page_nodes.hpp"

#include <latin_generated.hpp>
#include <sager.hpp>
#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Site {

struct Form {
  std::string first{};
  std::string rest{};
  friend bool operator==(const Form&, const Form&) = default;
};

template <typename Value> std::string_view labelOf(const Value value) {
  return value == Value{} ? std::string_view{} : latin::label(value);
}

inline std::string withCapital(const std::string_view name) {
  std::string out{name};
  out.front() = char(out.front() - 'a' + 'A');
  return out;
}

inline Form formOf(const latin::Analysis& grammar) {
  using latin::Part;
  constexpr std::string_view persons[] = {"", "1st person", "2nd person", "3rd person"};

  const auto part = grammar.part;
  const auto person = grammar.person.value;
  Form form{};

  if (grammar.caseOf != latin::Case::any)
    form.first = withCapital(labelOf(grammar.caseOf));
  else if (person != 0)
    form.first = persons[person];
  else if (grammar.mood != latin::Mood::any)
    form.first = withCapital(labelOf(grammar.mood));
  else
    form.first = withCapital(labelOf(part));

  const auto add = [&](const std::string_view text) {
    if (text.empty())
      return;
    if (!form.rest.empty())
      form.rest += ' ';
    form.rest += text;
  };
  add(labelOf(grammar.number));
  add(labelOf(grammar.gender));
  add(labelOf(grammar.tense));
  add(labelOf(grammar.voice));
  if (person != 0)
    add(labelOf(grammar.mood));
  if (part == Part::participle || part == Part::supine)
    add(labelOf(part));
  if (grammar.comparison != latin::Comparison::positive)
    add(labelOf(grammar.comparison));
  add(labelOf(grammar.numeralSort));
  return form;
}

struct Entry {
  std::string title{};
  std::string meaning{};
  friend bool operator==(const Entry&, const Entry&) = default;
};

inline std::string_view withoutOuterSpaces(std::string_view text) {
  text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
  return text.substr(0, text.find_last_not_of(' ') + 1);
}

inline std::vector<std::string_view> senses(const std::string_view meaning) {
  std::vector<std::string_view> out{};
  std::size_t begin = 0;
  const auto cutAt = [&](const std::size_t end) {
    if (const auto sense = withoutOuterSpaces(meaning.substr(begin, end - begin)); !sense.empty())
      out.push_back(sense);
    begin = end + 1;
  };

  int openBrackets = 0;
  for (std::size_t at = 0; at < meaning.size(); ++at) {
    const char letter = meaning[at];
    if (letter == '(' || letter == '[')
      ++openBrackets;
    else if ((letter == ')' || letter == ']') && openBrackets > 0)
      --openBrackets;
    else if ((letter == ',' || letter == ';') && openBrackets == 0)
      cutAt(at);
  }
  cutAt(meaning.size());
  return out;
}

inline bool isExplanation(const std::string_view sense) { return sense.starts_with('(') || sense.starts_with('['); }

inline std::string shortOf(const Entry& entry) {
  constexpr std::size_t kMostSenses = 3;
  const auto all = senses(entry.meaning);

  std::string out{};
  std::size_t taken = 0;
  for (const auto sense : all) {
    if (isExplanation(sense))
      continue;
    out += (out.empty() ? "" : ", ") + std::string{sense};
    if (++taken == kMostSenses)
      return out;
  }

  const bool isOnlyExplained = out.empty() && !all.empty();
  return isOnlyExplained ? std::string{all.front()} : out;
}

struct Pair {
  std::uint32_t entry{};
  std::uint32_t form{};
  friend bool operator==(const Pair&, const Pair&) = default;
};

struct Choices {
  std::vector<Entry> entries{};
  std::vector<Form> forms{};
  std::vector<Pair> pairs{};
  std::vector<std::uint32_t> pairOf{};
};

// INFO: Of a PronounKind or a PackonKind. WORDS gives ipse and isse no kind.
template <typename Kind> std::string pronounOf(const Kind kind) {
  if (kind == Kind::any)
    return "pronoun";
  return kind == Kind::adjectival ? "pronominal adjective" : std::string{labelOf(kind)} + " pronoun";
}

inline std::string titleOfReading(const whitaker::Result& result, const whitaker::WordIndex word,
                                  const std::size_t reading, const latin::DictionaryWord& entry) {
  const auto dictionaryForm = whitaker::dictionaryForm(result, word, reading);
  if (const std::string_view text{dictionaryForm.text}; !text.empty())
    return std::string{text};

  // INFO: Only a pronoun like qui or se, and a numeral like XII, have none.
  if (entry.part == latin::Part::pronoun)
    return pronounOf(latin::PronounKind{entry.kind.value});
  return std::string{labelOf(entry.part)};
}

inline Choices choicesOf(const whitaker::Result& result, const whitaker::WordIndex word) {
  const auto findOrAdd = [](auto& list, auto item) {
    const auto at = std::ranges::find(list, item);
    const auto place = std::uint32_t(at - list.begin());
    if (at == list.end())
      list.push_back(std::move(item));
    return place;
  };

  Choices out{};
  for (std::size_t reading = 0; reading < whitaker::readingCount(result, word); ++reading) {
    const auto detail = whitaker::detail(result, word, reading);

    const auto entry =
        findOrAdd(out.entries, Entry{.title = titleOfReading(result, word, reading, detail.dictionaryWord),
                                     .meaning = detail.meaning});
    const auto form = findOrAdd(out.forms, formOf(detail.form.grammar));
    out.pairOf.push_back(findOrAdd(out.pairs, Pair{.entry = entry, .form = form}));
  }
  return out;
}

inline std::size_t rowsOn(const Choices& choices, const Side side) {
  return side == Side::entry ? choices.entries.size() : choices.forms.size();
}

inline std::uint32_t rowOf(const Choices& choices, const Side side, const std::size_t reading) {
  const auto pair = choices.pairs[choices.pairOf[reading]];
  return side == Side::entry ? pair.entry : pair.form;
}

struct LiveWord {
  const Sager::LiveReadings& live;
  Sager::ReadingsAt at{};
};

inline bool isLeft(const LiveWord word, const std::size_t reading) { return word.live.isLeft(word.at, reading); }

inline std::vector<bool> pairsLeft(const Choices& choices, const LiveWord live) {
  std::vector<bool> left(choices.pairs.size());
  for (std::size_t reading = 0; reading < choices.pairOf.size(); ++reading)
    if (isLeft(live, reading))
      left[choices.pairOf[reading]] = true;
  return left;
}

inline std::size_t leftIn(const Choices& choices, const LiveWord live) {
  return std::size_t(std::ranges::count(pairsLeft(choices, live), true));
}

inline bool isRowLeft(const Choices& choices, const LiveWord live, const Side side, const std::size_t row) {
  for (std::size_t reading = 0; reading < choices.pairOf.size(); ++reading)
    if (isLeft(live, reading) && rowOf(choices, side, reading) == row)
      return true;
  return false;
}

inline std::size_t rowsLeft(const Choices& choices, const LiveWord live, const Side side) {
  std::size_t left = 0;
  for (std::size_t row = 0; row < rowsOn(choices, side); ++row)
    left += isRowLeft(choices, live, side, row);
  return left;
}

inline std::string meansIn(const Choices& choices, const LiveWord live) {
  constexpr std::size_t kMostMeanings = 4;
  std::vector<std::string> meanings{};
  std::vector<bool> isSeen(choices.entries.size());

  for (std::size_t reading = 0; reading < choices.pairOf.size() && meanings.size() < kMostMeanings; ++reading) {
    const auto entry = rowOf(choices, Side::entry, reading);
    if (!isLeft(live, reading) || isSeen[entry])
      continue;
    isSeen[entry] = true;

    auto meaning = shortOf(choices.entries[entry]);
    if (!meaning.empty() && !std::ranges::contains(meanings, meaning))
      meanings.push_back(std::move(meaning));
  }

  std::string out{};
  for (const auto& meaning : meanings)
    out += (out.empty() ? "" : " / ") + meaning;
  return out;
}

} // namespace Site
