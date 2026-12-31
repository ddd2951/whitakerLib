#pragma once

#include "card.hpp"
#include "choices.hpp"
#include "deck.hpp"
#include "making.hpp"
#include "reading_window.hpp"

#include <sager.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Site {

inline std::vector<Choices> choicesOf(const Sager::Passage& passage) {
  std::vector<Choices> out{};
  out.reserve(passage.words.size());
  for (std::size_t word = 0; word < passage.words.size(); ++word)
    out.push_back(choicesOf(passage.result, whitaker::WordIndex{word}));
  return out;
}

inline LiveWord liveOf(const Screen& screen, const Sager::World& world, const std::size_t word) {
  return {.live = world.live, .at = screen.session.passage.words[word].readings};
}

inline void addToTerminal(Screen& screen, TerminalEntry entry) {
  // INFO: Every draw goes through all the entries, so they can't grow forever.
  constexpr std::size_t kMostEntries = 500;
  auto& entries = screen.terminal.entries;
  if (entries.size() == kMostEntries)
    entries.erase(entries.begin());
  entries.push_back(std::move(entry));
}

// INFO: Sager counts the sentences of a book from 1. One of the reader's own is not in it.
inline std::optional<std::uint32_t> sentenceOpenIn(const Sager::Session& session) {
  const auto& open = session.open;
  return open.isOwn || open.number == 0 ? std::nullopt : std::optional{std::uint32_t(open.number - 1)};
}

inline bool updateGlosses(TextSentence& sentence, const Sager::Session& session) {
  bool isChanged = false;
  for (std::size_t word = 0; word < sentence.words.size(); ++word) {
    const std::string gloss{Sager::glossOf(session, word)};
    isChanged |= gloss != std::exchange(sentence.words[word].gloss, gloss);
  }
  return isChanged;
}

inline Sager::Outcome runLine(Screen& screen, const std::string_view line) {
  const auto outcome = Sager::run(bookOf(screen), screen.session, line);
  if (outcome.ran != Sager::Ran::ok)
    return outcome;

  auto& solving = screen.solving;
  const auto sentence = sentenceOpenIn(screen.session);
  if (solving.openInSager != sentence) {
    solving.openInSager = sentence;
    solving.unfoldedGroup.reset();
    solving.choices = sentence ? choicesOf(screen.session.passage) : std::vector<Choices>{};
  }

  if (auto* const shown = sentence ? sentenceIfShown(screen, *sentence) : nullptr)
    if (updateGlosses(*shown, screen.session))
      screen.closedParagraphs.clear();
  return outcome;
}

inline Answer answerOf(const Sager::Fit& fit, const Effect effect) {
  return {.words = {std::uint16_t(fit.words[0]), std::uint16_t(fit.words[1])},
          .taken = std::uint16_t(fit.taken),
          .effect = effect};
}

inline std::vector<Answer> answersOf(Sager::Session& session, const Card& card) {
  std::vector<Answer> out{};
  eachPlace(session, card, [&](const Sager::Fit& fit, const Effect effect) {
    out.push_back(answerOf(fit, effect));
    return true;
  });

  // INFO: A card with a choice gives every keep before the first remove. The two of a word belong together.
  std::ranges::stable_sort(out, {}, &Answer::words);
  return out;
}

inline std::uint32_t secondWordOf(const Answer& answer) { return answer.words[1]; }

inline std::optional<std::uint32_t> unfoldedWord(const Held& held) {
  if (held.headings.empty())
    return std::nullopt;
  return held.headings.size() == 1 ? std::optional{held.headings.front().word} : held.pickedSecondWord;
}

inline std::span<const Answer> answersShown(const Held& held) {
  if (held.headings.empty())
    return held.answers;

  const auto unfolded = unfoldedWord(held);
  if (!unfolded)
    return {};
  return std::ranges::equal_range(held.answers, *unfolded, {}, secondWordOf);
}

inline void addHeading(Screen& screen, const Sager::Fit& fit) {
  auto& headings = screen.held.headings;
  const auto word = std::uint32_t(fit.words[1]);
  const auto at = std::ranges::lower_bound(headings, word, {}, &Heading::word);
  if (at != headings.end() && at->word == word)
    return;

  const auto& world = isChoice(screen.held.card.rule) ? screen.session.world : fit.left;
  headings.insert(at, {.word = word, .meaning = meansIn(screen.solving.choices[word], liveOf(screen, world, word))});
}

inline std::size_t removedBy(const Screen& screen, const Sager::Fit& fit) {
  const auto removedFrom = [&](const std::size_t word) {
    const auto& choices = screen.solving.choices[word];
    return leftIn(choices, liveOf(screen, screen.session.world, word)) -
           leftIn(choices, liveOf(screen, fit.left, word));
  };
  const auto [first, second] = fit.words;
  return removedFrom(first) + (second != first ? removedFrom(second) : 0);
}

// INFO: Meanings are made only for the answers shown, as a card can have far more.
inline void showAnswers(Screen& screen) {
  auto& held = screen.held;
  held.rows.clear();
  const auto shown = answersShown(held);
  if (shown.empty())
    return;

  const auto firstShown = std::size_t(shown.data() - held.answers.data());
  eachPlace(screen.session, held.card, [&](const Sager::Fit& fit, Effect) {
    if (!held.headings.empty() && fit.words[1] != secondWordOf(shown.front()))
      return true;

    // NOTE: The search finds the answers of one second word in the order they are kept.
    const auto word = fit.words[0];
    held.rows.push_back({.answer = firstShown + held.rows.size(),
                         .meaning = meansIn(screen.solving.choices[word], liveOf(screen, fit.left, word)),
                         .removed = removedBy(screen, fit)});
    return held.rows.size() != shown.size();
  });
}

inline void findAnswers(Screen& screen) {
  auto& held = screen.held;
  held.answers.clear();
  held.headings.clear();

  if (const auto* const card = cardNamed(screen.decks, held.card.name)) {
    held.card = *card;
    eachPlace(screen.session, held.card, [&](const Sager::Fit& fit, const Effect effect) {
      held.answers.push_back(answerOf(fit, effect));
      if (takesTwoPicks(held.card.rule))
        addHeading(screen, fit);
      return true;
    });
  }
  if (held.answers.empty()) {
    held = {};
    return;
  }

  std::ranges::stable_sort(held.answers, {}, secondWordOf);
  showAnswers(screen);
}

inline void foldOrUnfold(Screen& screen, const std::uint32_t word) {
  auto& held = screen.held;
  const bool isAlwaysUnfolded = held.headings.size() == 1;
  if (isAlwaysUnfolded)
    return;

  auto& picked = held.pickedSecondWord;
  picked = picked == word ? std::nullopt : std::optional{word};
  showAnswers(screen);
}

inline std::string playLine(const Screen& screen, const Answer& answer) {
  return groupOf(screen.held.card, screen.session.passage, {answer.words[0], answer.words[1]}, answer.effect);
}

inline void findPlaces(Screen& screen) {
  if (!screen.making)
    return;

  auto& making = *screen.making;
  making.placesInSentence = 0;
  making.fitsWord.assign(screen.session.passage.words.size(), false);
  if (!screen.solving.openInSager || isEmpty(making.card.rule))
    return;

  eachPlace(screen.session, making.card, [&](const Sager::Fit& fit, Effect) {
    const auto [first, second] = fit.words;
    const bool isSameWordAgain = first == second && making.fitsWord[first];
    if (!isSameWordAgain)
      ++making.placesInSentence;

    making.fitsWord[first] = true;
    making.fitsWord[second] = true;
    return true;
  });
}

inline bool fitsSomewhere(Sager::Session& session, const Card& card) {
  bool isFound = false;
  eachPlace(session, card, [&](const Sager::Fit&, Effect) {
    isFound = true;
    return false;
  });
  return isFound;
}

inline void drawHand(Screen& screen) {
  auto& hand = screen.solving.hand;
  const auto drawIfFits = [&](const Card& card) {
    if (fitsSomewhere(screen.session, card))
      hand.push_back(card);
  };

  hand.clear();
  for (const auto& card : kSiteCards)
    drawIfFits(card);
  for (const auto& deck : screen.decks)
    for (const auto& own : deck.cards)
      if (isFoundByName(screen.decks, own))
        drawIfFits(own);
}

inline void refresh(Screen& screen) {
  findPlaces(screen);
  screen.held.previewedAnswer.reset();
  if (!screen.solving.openInSager) {
    screen.solving.hand.clear();
    screen.held = {};
    return;
  }

  drawHand(screen);
  if (isHolding(screen.held))
    findAnswers(screen);
}

inline bool previewAnswer(Screen& screen, const std::optional<std::size_t> answer) {
  auto& held = screen.held;
  const bool isPastTheLast = answer && *answer >= held.answers.size();
  if (held.previewedAnswer == answer || isPastTheLast)
    return false;

  held.previewedAnswer = answer;
  if (!answer)
    return true;

  const auto* const after = Sager::preview(screen.session, playLine(screen, held.answers[*answer]));
  const auto& world = after != nullptr ? *after : screen.session.world;

  held.leftInPreview.clear();
  for (std::size_t word = 0; word < screen.solving.choices.size(); ++word)
    held.leftInPreview.push_back(leftIn(screen.solving.choices[word], liveOf(screen, world, word)));
  return true;
}

inline void run(Screen& screen, const std::string& line) {
  addToTerminal(screen, {.isCommand = true, .text = line});

  auto& refusal = screen.solving.refusal;
  refusal = Sager::saidOf(runLine(screen, line).ran);
  if (!refusal.empty())
    addToTerminal(screen, {.text = refusal});

  refresh(screen);
}

inline void openSentence(Screen& screen, const std::uint32_t sentence) {
  if (screen.solving.openInSager != sentence)
    run(screen, "open " + std::to_string(sentence + 1));
}

inline void followOnPage(Screen& screen, const Sager::Asks asks) {
  auto& solving = screen.solving;
  solving.refusal.clear();

  const auto sentence = solving.openInSager;
  if (!sentence) {
    solving.isOpenOnPage = false;
    return;
  }
  if (asks == Sager::Asks::toLook)
    return;

  auto& picked = solving.pickedPlace;
  if (picked.sentence != *sentence)
    picked = {.sentence = *sentence};
  if (asks == Sager::Asks::toSelect)
    picked.word = screen.session.selected[0];

  screen.scroll = Scroll::sentence;
  solving.isOpenOnPage = true;
}

inline Place openOnPage(const Screen& screen) {
  return screen.solving.isOpenOnPage ? screen.solving.pickedPlace : Place{.sentence = kNone};
}

inline void goOnReading(Screen& screen, const Place top, const Place open) {
  if (open.sentence != kNone && runLine(screen, "open " + std::to_string(open.sentence + 1)).ran == Sager::Ran::ok) {
    followOnPage(screen, Sager::Asks::toOpen);
    if (open.word < screen.session.passage.words.size())
      screen.solving.pickedPlace = open;
    refresh(screen);
  }

  if (top.sentence != kNone)
    screen.readFrom = top;
  screen.scroll = Scroll::top;
}

inline const TextWord* pickedWord(const Screen& screen) {
  const auto& picked = screen.solving.pickedPlace;
  if (!screen.solving.isOpenOnPage || screen.solving.openInSager != picked.sentence)
    return nullptr;

  const auto* const sentence = sentenceIfShown(screen, picked.sentence);
  return sentence != nullptr ? &sentence->words[picked.word] : nullptr;
}

inline void writeGloss(Screen& screen, const std::string_view text) {
  const auto* const word = pickedWord(screen);
  const auto gloss = withoutOuterSpaces(text);
  if (word == nullptr || word->gloss == gloss)
    return;

  const auto newGloss = gloss.empty() ? "" : ' ' + std::string{gloss};
  run(screen, "meaning " + word->name + newGloss);
}

// INFO: False when it stays in the box, and then nothing may close the sentence.
inline bool keepDraft(Screen& screen) {
  auto& solving = screen.solving;
  if (!solving.glossDraft)
    return true;

  solving.refusal.clear();
  writeGloss(screen, *solving.glossDraft);
  if (!solving.refusal.empty()) {
    solving.refusal = "This meaning can't be kept: " + solving.refusal;
    return false;
  }

  solving.glossDraft.reset();
  return true;
}

inline std::size_t rowsLeftOfPicked(const Screen& screen, const Side side) {
  const auto word = screen.solving.pickedPlace.word;
  return rowsLeft(screen.solving.choices[word], liveOf(screen, screen.session.world, word), side);
}

inline void runOnRow(Screen& screen, const std::string_view command, const Side side, const std::uint32_t row) {
  const auto* const word = pickedWord(screen);
  if (word == nullptr)
    return;

  const auto at = screen.solving.pickedPlace.word;
  const auto& choices = screen.solving.choices[at];
  const auto live = liveOf(screen, screen.session.world, at);

  std::string readings{};
  for (std::size_t reading = 0; reading < choices.pairOf.size(); ++reading) {
    const bool isInRow = rowOf(choices, side, reading) == row;
    if (isInRow && isLeft(live, reading))
      readings += (readings.empty() ? "" : " ") + std::to_string(reading);
  }

  if (!readings.empty())
    run(screen, std::string{command} + ' ' + word->name + '[' + readings + ']');
}

} // namespace Site
