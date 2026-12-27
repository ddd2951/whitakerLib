#pragma once

#include "boxes.hpp"
#include "buttons_and_menus.hpp"
#include "own_cards.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace Site {

inline std::string labelOf(const RolePart part) {
  return (part.isNot ? "not " : "") + std::string{partName(part.value)};
}

inline std::uint32_t slotBox(Page& page, const std::uint32_t parent, const Making& making, const Slot slot,
                             const std::string_view title) {
  const auto part = making.pickedPart;
  const bool canPutHere = part && canTake(slot, *part);
  const auto at = canPutHere ? box(page, parent, stylesOf(Style::siteSlot, Style::chosen),
                                   putEvent(page, {.press = Press::putPart, .row = *part, .slot = slot}))
                             : box(page, parent, stylesOf(Style::siteSlot));
  textLine(page, at, title, stylesOf(Style::dim));
  return at;
}

inline void partBox(Page& page, const std::uint32_t parent, const Slot slot, const std::uint32_t part,
                    const std::string_view label) {
  const auto at = box(page, parent, stylesOf(Style::sitePart, Style::siteLift),
                      putEvent(page, {.press = Press::liftPart, .row = part, .slot = slot}));
  if (slot == Slot::both)
    textLine(page, at, label);
  else
    button(page, at, buttons::turnPart(slot, part, label));
  button(page, at, buttons::takePart(slot, part));
}

inline void wordSlot(Page& page, const std::uint32_t parent, const Making& making, const Slot slot,
                     const std::string_view title) {
  const auto at = slotBox(page, parent, making, slot, title);
  const auto parts = partsOf(roleAt(making.card.rule, slot));
  for (const auto part : parts)
    partBox(page, at, slot, part.value, labelOf(part));
  if (parts.empty())
    textLine(page, at, "anything", stylesOf(Style::dim));
}

inline void matchSlot(Page& page, const std::uint32_t parent, const Making& making) {
  const auto at = slotBox(page, parent, making, Slot::both, "The same in both");
  const auto match = making.card.rule.match.same;
  for (auto part = kFirstMatchPart; part < kPartCount; ++part)
    if ((match & matchBit(part)) != 0)
      partBox(page, at, Slot::both, part, partName(part));
  if (match == 0)
    textLine(page, at, "nothing", stylesOf(Style::dim));
}

inline std::uint32_t titledRow(Page& page, const std::uint32_t parent, const std::string_view title) {
  const auto at = box(page, parent, stylesOf(Style::rows));
  span(page, at, title, stylesOf(Style::dim));
  return at;
}

inline void pickButton(Page& page, const std::uint32_t parent, const Making& making, const std::uint32_t part) {
  const bool isPicked = making.pickedPart == part && !making.liftedFrom;
  button(page, parent, buttons::pickPart(part, isPicked));
}

inline void namesToPick(Page& page, const std::uint32_t parent, const Making& making) {
  static_assert(std::ranges::is_sorted(Sager::kValues, {}, &Sager::NamedValue::field));

  std::optional<Sager::Field> field{};
  std::uint32_t row{};
  for (std::uint32_t part = 0; part < kFirstMatchPart; ++part) {
    if (field != Sager::kValues[part].field) {
      field = Sager::kValues[part].field;
      row = titledRow(page, parent, Sager::kColumns[std::size_t(*field)].name);
    }
    pickButton(page, row, making, part);
  }
}

inline void matchesToPick(Page& page, const std::uint32_t parent, const Making& making) {
  const auto row = titledRow(page, parent, "same");
  for (auto part = kFirstMatchPart; part < kPartCount; ++part)
    // INFO: These two are the library's own numbers for how a word is declined.
    if (partName(part) != "which" && partName(part) != "variant")
      pickButton(page, row, making, part);
}

inline void nameRow(Page& page, const std::uint32_t parent, const Making& making) {
  const auto row = titledRow(page, parent, "Name");
  add(page, row,
      {.kind = Kind::input,
       .text = putText(page, making.card.name),
       .event = putEvent(page, {.press = Press::nameCard})});
}

inline void effectRow(Page& page, const std::uint32_t parent, const CardRule& rule) {
  const auto row = titledRow(page, parent, "It does");
  if (rule.wordCount == 2) {
    textLine(page, row, "keep what fits in both");
    return;
  }
  for (const auto effect : {Effect::keep, Effect::remove, Effect::either})
    button(page, row, buttons::setEffect(effect, rule.effect));
}

inline void archRow(Page& page, const std::uint32_t parent, const CardRule& rule) {
  const auto row = titledRow(page, parent, "Arch");
  for (const auto arch : {Arch::none, Arch::over, Arch::under})
    button(page, row, buttons::setArch(arch, rule.tie));
}

inline void deckRow(Page& page, const std::uint32_t parent, const Making& making, const std::span<const Deck> decks) {
  const auto row = titledRow(page, parent, "Deck");
  if (!std::ranges::contains(decks, kDeckForNewCards, &Deck::name))
    button(page, row, buttons::setDeck(kNone, kDeckForNewCards, making.deck));
  for (std::uint32_t deck = 0; deck < decks.size(); ++deck)
    if (!isRemoved(decks[deck]))
      button(page, row, buttons::setDeck(deck, decks[deck].name, making.deck));
}

inline void saveRow(Page& page, const std::uint32_t parent, const Making& making) {
  const auto row = box(page, parent, stylesOf(Style::rows));
  button(page, row, buttons::kSaveCard);
  if (making.savedAt)
    button(page, row, buttons::kSaveCopy);
  if (!making.said.empty())
    textLine(page, row, making.said);
}

inline std::string saidOfPlaces(const Making& making, const bool isSentenceOpen) {
  if (!isSentenceOpen)
    return "Open a sentence to see where it fits.";
  if (isEmpty(making.card.rule))
    return "Drag a grammatical feature onto a word, or select the feature and then the word.";
  const auto count = making.placesInSentence;
  return "Fits in " + std::to_string(count) + (count == 1 ? " place" : " places") + " in your sentence";
}

inline void cardWindow(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto& making = *screen.making;
  const auto& rule = making.card.rule;
  const auto at = box(page, parent, stylesOf(Style::siteWindow));

  const auto head = box(page, at, stylesOf(Style::head));
  textLine(page, head, making.savedAt ? "Change a card" : "Make a card");
  button(page, head, buttons::closeCard(making.isAskingToClose));

  nameRow(page, at, making);
  const auto words = box(page, at, stylesOf(Style::siteLinks));
  wordSlot(page, words, making, Slot::a, "a, the first word");
  wordSlot(page, words, making, Slot::b, "b, the second word");
  matchSlot(page, at, making);

  effectRow(page, at, rule);
  archRow(page, at, rule);
  deckRow(page, at, making, screen.decks);
  textLine(page, at, saidOfPlaces(making, screen.solving.openInSager.has_value()), stylesOf(Style::dim));
  saveRow(page, at, making);

  const auto parts = box(page, at, stylesOf(Style::siteParts));
  namesToPick(page, parts, making);
  matchesToPick(page, parts, making);
}

inline bool changeRule(Making& making, const Event event) {
  auto& rule = making.card.rule;
  switch (event.press) {
    case Press::putPart:
      putPicked(making, event.slot);
      return true;

    case Press::takePart:
      takePart(rule, event.slot, event.row);
      return true;

    case Press::turnPart:
      // INFO: With a part in hand, a press on another part is a press on the place it is in.
      if (making.pickedPart && canTake(event.slot, *making.pickedPart))
        putPicked(making, event.slot);
      else
        turnPart(rule, event.slot, event.row);
      return true;

    case Press::setEffect:
      rule.effect = Effect(event.row);
      return true;

    case Press::setArch:
      rule.tie = Arch(event.row);
      countWords(rule);
      return true;

    default:
      return false;
  }
}

inline void pressInWindow(Screen& screen, const Event event) {
  auto& making = *screen.making;
  const bool wasAskingToClose = std::exchange(making.isAskingToClose, false);
  making.said.clear();

  switch (event.press) {
    case Press::closeCard:
      making.isAskingToClose = isChanged(making) && !wasAskingToClose;
      if (!making.isAskingToClose)
        screen.making.reset();
      return;

    case Press::saveCard:
    case Press::saveCopy:
      saveCard(screen, event.press == Press::saveCopy);
      return;

    case Press::setDeck:
      making.deck = event.row < screen.decks.size() ? std::string_view{screen.decks[event.row].name} : kDeckForNewCards;
      return;

    case Press::pickPart:
      making.pickedPart = making.pickedPart == event.row ? std::nullopt : std::optional{event.row};
      making.liftedFrom.reset();
      return;

    default:
      if (changeRule(making, event))
        findPlaces(screen);
  }
}

inline void lift(Screen& screen, const Event event) {
  const bool isNew = event.press == Press::pickPart;
  const bool isInCard = event.press == Press::liftPart;
  if (!screen.making || (!isNew && !isInCard))
    return;

  screen.making->pickedPart = event.row;
  screen.making->liftedFrom = isInCard ? std::optional{event.slot} : std::nullopt;
}

inline bool letGo(Screen& screen, const bool isOutsideWindow) {
  if (!screen.making)
    return false;

  const auto part = std::exchange(screen.making->pickedPart, std::nullopt);
  const auto from = std::exchange(screen.making->liftedFrom, std::nullopt);
  if (!isOutsideWindow || !part || !from)
    return false;

  pressInWindow(screen, {.press = Press::takePart, .row = *part, .slot = *from});
  return true;
}

} // namespace Site
