#pragma once

#include <whitaker.hpp>

#include <cstdint>
#include <string_view>
#include <type_traits>

namespace whitaker::grammar {

enum class Side : std::uint8_t {
  first,
  second,
};

enum class Scope : std::uint8_t {
  near,
  phrase,
  clause,
};

enum class Direction : std::uint8_t {
  both,
  after,
  before,
};

struct Rule {
  std::string_view id{};
  std::string_view label{};
  std::string_view question{};
  Side anchor{};
  Scope scope{};
  Direction direction{};
  std::uint16_t linkKind{};
  std::string_view hint{};
  bool (*check)(const ReadingDetail&, const ReadingDetail&){};
};
static_assert(std::is_trivially_copyable_v<Rule>);

constexpr bool agreesOrUnset(const auto first, const auto second) {
  return first == decltype(first){} || second == decltype(second){} || first == second;
}

constexpr bool finiteVerb(const latin::Analysis& form) {
  using namespace latin;
  return form.part == Part::verb && form.mood != Mood::infinitive;
}

constexpr bool nominal(const latin::Analysis& form) {
  using namespace latin;
  return form.part == Part::noun || form.part == Part::pronoun || form.part == Part::packon ||
         form.part == Part::adjective || form.part == Part::participle ||
         (form.part == Part::numeral && form.numeralSort != NumeralSort::adverbial);
}

constexpr bool relativeWord(const ReadingDetail& reading) {
  using namespace latin;
  const auto& dictionary = reading.dictionaryWord;
  return (dictionary.part == Part::pronoun && PronounKind{dictionary.kind.value} == PronounKind::relative) ||
         (dictionary.part == Part::packon && PackonKind{dictionary.kind.value} == PackonKind::relative);
}

constexpr bool genderAgrees(const latin::Gender first, const latin::Gender second) {
  using namespace latin;
  if (first == Gender::common)
    return second != Gender::neuter;
  if (second == Gender::common)
    return first != Gender::neuter;
  return agreesOrUnset(first, second);
}

} // namespace whitaker::grammar
