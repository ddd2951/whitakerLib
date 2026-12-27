#pragma once

#include <sager.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// INFO: A card is a group with a and b for its words, and playing it puts the words there. Sager only gets the group.
namespace Site {

enum class Effect : std::uint8_t {
  keep,
  remove,
  // INFO: The reader says which of the two when playing the card.
  either,
};

enum class Arch : std::uint8_t {
  none,
  over,
  under,
};

// INFO: A card made ready to find where it fits, so that its group need not be run on every pair of words.
struct CardRule {
  std::array<Sager::Columns, 2> roles{};
  Sager::Requirement match{};
  Effect effect{};
  Arch tie{};
  std::uint8_t wordCount{};
  friend bool operator==(const CardRule&, const CardRule&) = default;
};

inline bool isChoice(const CardRule& rule) { return rule.effect == Effect::either; }

inline bool takesTwoPicks(const CardRule& rule) { return rule.wordCount == 2 || isChoice(rule); }

// INFO: A card on two words can only keep, as remove would not say of which one.
inline void countWords(CardRule& rule) {
  const bool saysOfB = rule.roles[1] != Sager::Columns{} || rule.match.same != 0 || rule.tie != Arch::none;
  rule.wordCount = saysOfB ? 2 : 1;
  if (saysOfB)
    rule.effect = Effect::keep;
}

inline std::optional<std::uint8_t> takePlace(std::string_view& line) {
  const auto name = line.substr(0, line.find_first_of(" ["));
  if (name != "a" && name != "b")
    return std::nullopt;

  line.remove_prefix(name.size());
  if (line.starts_with(' '))
    line.remove_prefix(1);
  return std::uint8_t(name == "a" ? 0 : 1);
}

inline constexpr std::string_view kEither = "keep or remove";

inline Sager::NameAndRest actionAndRest(const std::string_view line) {
  const auto rest = Sager::after(line, kEither);
  return rest ? Sager::NameAndRest{.name = kEither, .rest = *rest} : Sager::nameAndRest(line);
}

inline std::optional<Effect> effectNamed(const std::string_view action) {
  if (action == "keep")
    return Effect::keep;
  if (action == "remove")
    return Effect::remove;
  return action == kEither ? std::optional{Effect::either} : std::nullopt;
}

// INFO: Not nominative plural could mean not the one or not the other, so it is no role.
inline std::optional<Sager::Columns> allBut(Sager::Columns role) {
  if (std::ranges::count_if(role, [](const auto column) { return column != 0; }) != 1)
    return std::nullopt;

  for (auto& column : role)
    if (column != 0)
      column = std::uint16_t(~column);
  return role;
}

inline bool addRole(CardRule& rule, const std::string_view action, const std::size_t place, const std::string_view rest,
                    const bool isOnlyLine) {
  const auto effect = effectNamed(action);
  const auto brackets = Sager::bracketsIn(rest);
  auto role = brackets && brackets->name.empty() ? Sager::roleIn(brackets->rest) : std::nullopt;
  if (!effect || !role)
    return false;

  const bool saysWhatTheCardDoes = isOnlyLine && place == 0;
  if (saysWhatTheCardDoes)
    rule.effect = *effect;
  else if (effect == Effect::either)
    return false;
  else if (effect == Effect::remove)
    role = allBut(*role);
  if (!role)
    return false;

  for (std::size_t each = 0; each < role->size(); ++each)
    rule.roles[place][each] |= (*role)[each];
  return true;
}

inline bool addMatch(CardRule& rule, const std::string_view fields) {
  const auto requirement = Sager::requirementIn(fields);
  if (requirement)
    rule.match.same |= requirement->same;
  return requirement.has_value();
}

inline bool addTie(CardRule& rule, const std::string_view arch) {
  if (arch != "over" && arch != "under")
    return false;
  rule.tie = arch == "over" ? Arch::over : Arch::under;
  return true;
}

inline bool addLine(CardRule& rule, const std::string_view line, const bool isOnlyLine) {
  auto [action, rest] = actionAndRest(line);
  const auto place = takePlace(rest);
  if (!place)
    return false;
  if (action != "match" && action != "tie")
    return addRole(rule, action, *place, rest, isOnlyLine);

  const auto other = takePlace(rest);
  if (!other || *other == *place)
    return false;
  return action == "match" ? addMatch(rule, rest) : addTie(rule, rest);
}

using WrongLine = std::string_view;

inline std::expected<CardRule, WrongLine> ruleIn(const std::string_view lines) {
  if (lines.empty())
    return std::unexpected(lines);

  CardRule out{};
  std::optional<std::string_view> wrong{};
  const bool isOneLine = std::ranges::count(lines, '\n') == 1;
  Sager::forEachLine(lines, [&](const std::string_view line) {
    if (!wrong && !addLine(out, line, isOneLine))
      wrong = line;
  });
  if (wrong)
    return std::unexpected(*wrong);

  countWords(out);
  return out;
}

inline constexpr std::uint32_t kFirstMatchPart = std::size(Sager::kValues);
inline constexpr std::uint32_t kClausePart = kFirstMatchPart;
inline constexpr std::uint32_t kFirstColumnPart = kClausePart + 1;
inline constexpr std::uint32_t kPartCount = kFirstColumnPart + std::size(Sager::kColumns);

inline std::string_view partName(const std::uint32_t part) {
  if (part < kFirstMatchPart)
    return Sager::kValues[part].name;
  return part == kClausePart ? "clause" : Sager::kColumns[part - kFirstColumnPart].name;
}

inline std::uint16_t matchBit(const std::uint32_t part) {
  return part == kClausePart ? Sager::kSameClause : Sager::bitOf(Sager::kColumns[part - kFirstColumnPart].field);
}

struct RolePart {
  std::uint32_t value{};
  bool isNot{};
  friend bool operator==(const RolePart&, const RolePart&) = default;
};

inline std::vector<RolePart> partsOf(const Sager::Columns& ruledOut) {
  std::vector<RolePart> out{};
  for (std::uint32_t each = 0; each < std::size(Sager::kValues); ++each) {
    const auto& value = Sager::kValues[each];
    const auto column = ruledOut[std::size_t(value.field)];
    const bool isThisRuledOut = (column & value.bit) != 0;
    const bool isFieldRequired = (column & Sager::kAny) != 0;

    if (isFieldRequired && !isThisRuledOut)
      out.push_back({.value = each, .isNot = false});
    if (!isFieldRequired && isThisRuledOut)
      out.push_back({.value = each, .isNot = true});
  }
  return out;
}

inline std::string nameOf(const RolePart part) { return (part.isNot ? "!" : "") + std::string{partName(part.value)}; }

inline std::string namesOf(const Sager::Columns& role) {
  std::string out{};
  for (const auto part : partsOf(role))
    out += (out.empty() ? "" : " ") + nameOf(part);
  return out;
}

inline std::string namesOf(const Sager::Requirement match) {
  std::string out{};
  for (auto part = kFirstMatchPart; part < kPartCount; ++part)
    if ((match.same & matchBit(part)) != 0)
      out += (out.empty() ? "" : " ") + std::string{partName(part)};
  return out;
}

inline std::string_view nameOf(const Effect effect) {
  switch (effect) {
    case Effect::keep:
      return "keep";
    case Effect::remove:
      return "remove";
    case Effect::either:
      return kEither;
  }
  return {};
}

inline std::string linesOf(const CardRule& rule, const std::array<std::string, 2>& words = {"a", "b"}) {
  std::string out{};
  for (std::size_t place = 0; place < rule.wordCount; ++place)
    if (const auto names = namesOf(rule.roles[place]); !names.empty())
      out += std::string{nameOf(rule.effect)} + ' ' + words[place] + '[' + names + "]\n";

  const auto bothWords = words[0] + ' ' + words[1];
  if (rule.match.same != 0)
    out += "match " + bothWords + ' ' + namesOf(rule.match) + '\n';
  if (rule.tie != Arch::none)
    out += "tie " + bothWords + (rule.tie == Arch::over ? " over\n" : " under\n");
  return out;
}

struct Card {
  std::string name{};
  std::string_view about{"a card of yours"};
  CardRule rule{};
  friend bool operator==(const Card&, const Card&) = default;
};

inline const Card kSiteCards[] = {
    {.name = "agreement",
     .about = "a noun and a word that goes with it, with the same case, number and gender",
     .rule = ruleIn("keep a[noun]\n"
                    "keep b[pronoun adjective numeral participle !adverbial]\n"
                    "match a b clause case number gender\n"
                    "tie a b under\n")
                 .value()},
    {.name = "coordinatedSubject",
     .about = "one of several singular subjects, and their plural verb",
     .rule = ruleIn("keep a[noun pronoun adjective numeral participle "
                    "nominative singular !adverbial]\n"
                    "keep b[verb plural !infinitive]\n"
                    "tie a b over\n")
                 .value()},
    {.name = "finiteVerb",
     .about = "whether a word is its clause's verb",
     .rule = ruleIn("keep or remove a[verb !infinitive]\n").value()},
    {.name = "subject",
     .about = "a subject and its verb, with the same number",
     .rule = ruleIn("keep a[noun pronoun adjective numeral participle "
                    "nominative !adverbial]\n"
                    "keep b[verb !infinitive]\n"
                    "match a b clause number\n"
                    "tie a b over\n")
                 .value()},
};

inline std::string groupOf(const Card& card, const Sager::Passage& passage, const std::array<std::size_t, 2> words,
                           const Effect chosenByReader) {
  const std::array names{Sager::nameOfWord(passage, words[0]), Sager::nameOfWord(passage, words[1])};
  auto rule = card.rule;

  auto out = "group " + card.name + ' ' + names[0];
  if (rule.wordCount == 2)
    out += ' ' + names[1];
  if (isChoice(rule)) {
    rule.effect = chosenByReader;
    out += ' ' + std::string{nameOf(chosenByReader)};
  }
  return out + '\n' + linesOf(rule, names) + "done";
}

inline std::string withPlacesForWords(const Sager::Passage& passage, const Sager::NamedWords& words,
                                      const std::string_view line) {
  const auto [action, on] = Sager::nameAndRest(line);
  const auto bracket = std::min(on.find('['), on.size());
  auto rest = on.substr(0, bracket);

  std::string out{action};
  for (auto afterWord = rest; const auto word = Sager::takeWord(passage, afterWord); rest = afterWord) {
    const auto place = std::ranges::find(words, *word);
    if (place == words.end())
      break;
    out += place == words.begin() ? " a" : " b";
  }

  if (!rest.empty())
    out += ' ' + std::string{rest};
  return out + std::string{on.substr(bracket)};
}

inline std::optional<std::string> cardLinesIn(const Sager::Passage& passage, const std::string_view group) {
  const auto first = Sager::lineOf(group, 0);
  const auto nameAndWords = Sager::after(first, "group");
  if (!nameAndWords)
    return std::nullopt;
  const auto words = Sager::namedWordsIn(passage, Sager::nameAndRest(*nameAndWords).rest);
  if (!words || words->empty() || words->size() > 2)
    return std::nullopt;

  std::string out{};
  const auto inside = group.substr(std::min(first.size() + 1, group.size()));
  Sager::forEachLine(inside, [&](const std::string_view line) {
    if (line != "done")
      out += withPlacesForWords(passage, *words, line) + '\n';
  });
  return out;
}

inline bool isPlayed(const Sager::Passage& passage, const Sager::History& history, const std::string_view cardName,
                     const std::array<std::size_t, 2> words) {
  const auto done = std::span{history.lines}.first(history.now);
  return std::ranges::any_of(done, [&](const std::string_view lineOrGroup) {
    const auto nameAndWords = Sager::after(Sager::lineOf(lineOrGroup, 0), "group");
    if (!nameAndWords)
      return false;

    const auto [name, on] = Sager::nameAndRest(*nameAndWords);
    if (!Sager::isSameIgnoringAsciiCase(name, cardName))
      return false;
    const auto playedOn = Sager::namedWordsIn(passage, on);
    return playedOn && std::ranges::equal(*playedOn, words);
  });
}

inline void eachPlace(Sager::Session& session, const Card& card, const auto& visit) {
  const auto& rule = card.rule;
  const auto roles = std::span{rule.roles}.first(rule.wordCount);

  bool isGoing = true;
  const auto search = [&](const Effect effect) {
    const auto visitFit = [&](const Sager::Fit& fit) {
      // INFO: A card that takes nothing can still tie its two words, once.
      const bool isUseless = fit.taken == 0 && isPlayed(session.passage, session.history, card.name, fit.words);
      if (!isUseless)
        isGoing = visit(fit, effect);
      return isGoing;
    };
    const auto with = effect == Effect::keep ? Sager::WithRole::keep : Sager::WithRole::remove;
    // INFO: By reference, as std::function would allocate to hold it.
    Sager::eachFit(session, roles, with, rule.match, std::ref(visitFit));
  };

  if (rule.effect != Effect::remove)
    search(Effect::keep);
  if (rule.effect != Effect::keep && isGoing)
    search(Effect::remove);
}

} // namespace Site
