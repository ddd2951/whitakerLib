#pragma once

#include "own_cards.hpp"
#include "shelf_of_books.hpp"
#include "solve.hpp"

#include <sager.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// INFO: Sager's terminal in the page: the same lines as the terminal program takes, and the same answers. Lines about
//  cards are only for the page, as Sager knows none.
namespace Site {

inline constexpr Sager::ManualPage kCardLines[] = {
    {"cards", "cards", "shows the cards you can play"},
    {"fits", "fits card words", "shows where a card fits on the words, or in the whole sentence without any"},
    {"play", "play card words", "plays a card on its words, and writes out what it did"},
    {"createCard", "createCard name", "makes a card of your last group, for the deck My cards"},
};

inline std::string writtenCard(const Card& card) {
  std::string out = card.name + "\n    " + std::string{card.about} + '\n';
  Sager::forEachLine(linesOf(card.rule),
                     [&](const std::string_view line) { out += "    " + std::string{line} + '\n'; });
  return out;
}

inline std::string cardList(const Screen& screen) {
  std::string out{};
  for (const auto& card : kSiteCards)
    out += writtenCard(card);
  for (const auto& deck : screen.decks)
    for (const auto& card : deck.cards)
      out += writtenCard(card);
  return out;
}

inline std::string writtenAnswer(const Sager::Passage& passage, const Card& card, const Answer& answer) {
  const auto [first, second] = answer.words;

  std::string out = card.name + ' ' + Sager::nameOfWord(passage, first);
  if (second != first)
    out += ' ' + Sager::nameOfWord(passage, second);
  if (isChoice(card.rule))
    out += answer.effect == Effect::keep ? " keep" : " remove";
  return out + "  takes " + std::to_string(answer.taken) + '\n';
}

inline std::string fitsOf(Screen& screen, const std::string_view what) {
  const auto [name, on] = Sager::nameAndRest(what);
  const auto* const card = cardNamed(screen.decks, name);
  if (card == nullptr)
    return std::string{Sager::saidOf(Sager::Ran::noSuchOption)};

  const auto words = Sager::namedWordsIn(screen.session.passage, on);
  if (!words)
    return Sager::saidOfWords(screen.session.passage, on);

  const auto isNamed = [&](const std::uint32_t word) { return std::ranges::contains(*words, word); };
  std::string out{};
  for (const auto& answer : answersOf(screen.session, *card))
    if (words->empty() || isNamed(answer.words[0]) || isNamed(answer.words[1]))
      out += writtenAnswer(screen.session.passage, *card, answer);
  return out;
}

inline std::string createCard(Screen& screen, const std::string_view name) {
  if (!isCardName(name))
    return "a card has a name of up to " + std::to_string(kLongestCardName) + " letters, as in: createCard verbLast";
  if (cardNamed(screen.decks, name) != nullptr)
    return "that name is taken";

  const auto& history = screen.session.history;
  const auto last = history.now == 0 ? std::string_view{} : std::string_view{history.lines[history.now - 1]};

  const auto lines = cardLinesIn(screen.session.passage, last);
  const auto rule = lines ? ruleIn(*lines) : std::unexpected(last);
  if (!rule)
    return "first make a group that names its one or two words, as in: group verbLast est. Only keep, remove, match "
           "and tie can go in it, on those words and with names in the brackets";

  const Card card{.name = std::string{name}, .rule = *rule};
  putCard(screen.decks, kDeckForNewCards, card);
  return writtenCard(card);
}

inline std::optional<Effect> takeLastAsChoice(std::string_view& line) {
  const auto space = std::min(line.rfind(' '), line.size());
  const auto choice = effectNamed(line.substr(std::min(space + 1, line.size())));
  if (choice)
    line = line.substr(0, space);
  return choice;
}

inline std::expected<std::string, std::string> groupToPlay(const Screen& screen, const std::string_view played) {
  const auto& passage = screen.session.passage;
  const std::string none{Sager::saidOf(Sager::Ran::noSuchOption)};

  auto [name, on] = Sager::nameAndRest(played);
  const auto* const card = cardNamed(screen.decks, name);
  if (card == nullptr)
    return std::unexpected(none);

  const auto& rule = card->rule;
  const auto effect = isChoice(rule) ? takeLastAsChoice(on) : rule.effect;
  const auto words = Sager::namedWordsIn(passage, on);
  if (effect && words && words->size() == rule.wordCount)
    return groupOf(*card, passage, {(*words)[0], words->back()}, *effect);

  const auto said = Sager::saidOfWords(passage, on);
  if (isChoice(rule) && said == none)
    return std::unexpected(none + ", as in: play " + card->name + " est keep, or remove when it is not");
  if (isChoice(rule) || !words)
    return std::unexpected(said);

  const bool isOnTwo = rule.wordCount == 2;
  return std::unexpected(card->name + " needs " + (isOnTwo ? "two words" : "one word") + ", as in: play " + card->name +
                         (isOnTwo ? " Gallia est" : " est"));
}

inline std::optional<std::string> answerOfCards(Screen& screen, const std::string_view line) {
  if (line == "cards")
    return cardList(screen);
  if (const auto page = std::ranges::find(kCardLines, line, &Sager::ManualPage::name); page != std::end(kCardLines))
    return std::string{Sager::saidOf(Sager::Ran::noSuchOption)} + ", write it as: " + std::string{page->use};
  if (const auto asked = Sager::after(line, "help"))
    if (const auto* const page = std::ranges::find(kCardLines, *asked, &Sager::ManualPage::name);
        page != std::end(kCardLines))
      return std::string{page->use} + "\n    " + std::string{page->says};
  if (const auto name = Sager::after(line, "createCard"))
    return createCard(screen, *name);
  if (const auto what = Sager::after(line, "fits"))
    return fitsOf(screen, *what);
  return std::nullopt;
}

struct TypedAnswer {
  std::string text{};
  bool stopsPaste{};
};

inline TypedAnswer answerOfSager(Screen& screen, const std::string_view line) {
  const auto before = Sager::writtenSentence(screen.session);
  const auto outcome = runLine(screen, line.empty() ? "check" : line);
  screen.held = {};

  std::ostringstream out{};
  Sager::printAnswer(bookOf(screen), screen.session, outcome, line, before, out);
  if (line == "help")
    Sager::printPages(kCardLines, out);

  if (outcome.ran == Sager::Ran::ok)
    followOnPage(screen, outcome.asks);
  return {.text = std::move(out).str(), .stopsPaste = Sager::isNotOpened(outcome)};
}

inline TypedAnswer answerTo(Screen& screen, const std::string_view line) {
  if (auto answer = answerOfCards(screen, line))
    return {.text = std::move(*answer)};

  const auto played = Sager::after(line, "play");
  if (!played)
    return answerOfSager(screen, line);

  const auto group = groupToPlay(screen, *played);
  return group ? answerOfSager(screen, *group) : TypedAnswer{.text = group.error()};
}

inline void runTyped(Screen& screen) {
  auto& typedBefore = screen.terminal.typedBefore;
  const auto typed = std::exchange(screen.terminal.typed, {});
  if (!typed.empty() && (typedBefore.empty() || typedBefore.back() != typed))
    typedBefore.push_back(typed);
  screen.terminal.recalledAt = typedBefore.size();

  // INFO: An empty prompt is a line too, but there is none after the last line break.
  std::size_t at = 0;
  do {
    const auto line = Sager::lineOf(typed, at);
    at += line.size() + 1;
    addToTerminal(screen, {.isCommand = true, .text = std::string{line}});

    auto [answer, stopsPaste] = answerTo(screen, line);
    // INFO: Each line by itself, as many lines can rightly change many sentences.
    storeBooks(screen);
    answer.resize(answer.find_last_not_of('\n') + 1);
    if (!answer.empty())
      addToTerminal(screen, {.text = std::move(answer)});

    if (stopsPaste) {
      if (at < typed.size())
        addToTerminal(screen, {.text = std::string{Sager::kStoppedHere}});
      break;
    }
  } while (at < typed.size());
  refresh(screen);
}

inline std::vector<std::string> namesFor(const Screen& screen, const std::string_view before) {
  std::vector<std::string> out{};
  const auto add = [&](const auto& named) {
    for (const auto& each : named)
      out.emplace_back(each.name);
  };

  const auto bracket = before.find_last_of("[]");
  const bool isInBrackets = bracket != std::string_view::npos && before[bracket] == '[';

  if (before.empty()) {
    add(Sager::manual());
    add(kCardLines);

  } else if (isInBrackets) {
    add(Sager::kValues);

  } else if (before == "play " || before == "fits ") {
    add(kSiteCards);
    for (const auto& deck : screen.decks)
      add(deck.cards);

  } else {
    const auto& passage = screen.session.passage;
    for (std::size_t word = 0; word < passage.words.size(); ++word)
      out.push_back(Sager::nameOfWord(passage, word));
    if (before.starts_with("match "))
      add(Sager::kColumns);
  }
  return out;
}

inline bool beginsWith(const std::string_view name, const std::string_view begun) {
  return Sager::isSameIgnoringAsciiCase(name.substr(0, begun.size()), begun);
}

inline bool beginsWithoutMarks(const std::string_view name, const std::string_view begun) {
  return beginsWith(Sager::withoutMarks(name), Sager::withoutMarks(begun));
}

inline std::string_view sharedStart(const std::vector<std::string>& names) {
  const auto& first = names.front();
  std::string_view shared{first};
  for (const auto& name : names)
    while (!beginsWith(name, shared))
      shared.remove_suffix(1);

  // NOTE: Never half a letter, as a letter outside ASCII is more than one byte.
  while ((static_cast<unsigned char>(first[shared.size()]) & 0xC0) == 0x80)
    shared.remove_suffix(1);

  // INFO: Up to qui and not the space after it, so the next Tab shows qui 1 and qui 2.
  if (shared.ends_with(' '))
    shared.remove_suffix(1);
  return shared;
}

inline void complete(Screen& screen) {
  auto& typed = screen.terminal.typed;
  const auto lineAt = typed.rfind('\n') + 1;
  const auto wordAt = typed.find_last_of(" [!\n") + 1;
  const auto before = std::string_view{typed}.substr(lineAt, wordAt - lineAt);
  const auto begun = std::string_view{typed}.substr(wordAt);

  std::vector<std::string> fitting{};
  for (const auto begins : {beginsWith, beginsWithoutMarks})
    if (fitting.empty())
      for (auto& name : namesFor(screen, before))
        if (begins(name, begun) && !std::ranges::contains(fitting, name))
          fitting.push_back(std::move(name));
  if (fitting.empty())
    return;

  if (fitting.size() == 1) {
    typed.replace(wordAt, std::string::npos, fitting.front() + ' ');
    return;
  }
  if (const auto shared = sharedStart(fitting); shared.size() > begun.size() && beginsWithoutMarks(shared, begun)) {
    typed.replace(wordAt, std::string::npos, shared);
    return;
  }

  std::string all{};
  for (const auto& name : fitting)
    all += (all.empty() ? "" : "  ") + name;
  addToTerminal(screen, {.text = std::move(all)});
}

inline void recall(Terminal& terminal, const std::size_t at) {
  const auto& before = terminal.typedBefore;
  if (terminal.recalledAt == before.size())
    terminal.newLine = terminal.typed;

  terminal.recalledAt = at;
  terminal.typed = at < before.size() ? before[at] : terminal.newLine;
}

inline bool pressKey(Screen& screen, const std::string_view key) {
  auto& terminal = screen.terminal;
  const bool hasOlder = terminal.recalledAt > 0;
  const bool hasNewer = terminal.recalledAt < terminal.typedBefore.size();

  if (key == "Enter")
    runTyped(screen);
  else if (key == "Tab")
    complete(screen);
  else if (key == "ArrowUp" && hasOlder)
    recall(terminal, terminal.recalledAt - 1);
  else if (key == "ArrowDown" && hasNewer)
    recall(terminal, terminal.recalledAt + 1);
  else
    return false;
  return true;
}

} // namespace Site
