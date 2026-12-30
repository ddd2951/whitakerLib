#pragma once

#include "boxes.hpp"
#include "card.hpp"
#include "screen.hpp"
#include "shelf_of_books.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>

namespace Site::buttons {

inline constexpr std::string_view kCross = "\u00d7";
inline constexpr std::string_view kMinimise = "\u2013";

inline constexpr Button kMinimiseSentence{kMinimise, {.press = Press::minimiseSentence}};
inline constexpr Button kPutBack{"I don't know yet", {.press = Press::putBack}};

inline Button undo(const std::size_t now) { return {"Undo", {.press = Press::goTo, .row = std::uint32_t(now - 1)}}; }

inline Button crossRow(const Place place, const Side side, const std::size_t row) {
  return {kCross, {.press = Press::crossRow, .place = place, .side = side, .row = std::uint32_t(row)}};
}

inline constexpr Button kMinimisePanel{kMinimise, {.press = Press::minimise}};

inline Button openTab(const Tab tab, const bool isOpen) {
  const auto label = [&] -> std::string_view {
    switch (tab) {
      case Tab::cards:
        return "Cards";
      case Tab::history:
        return "History";
      case Tab::terminal:
        return "Terminal";
      case Tab::annotations:
        return "Annotations";
    }
    return {};
  };
  return {label(), {.press = Press::openTab, .tab = tab}, isOpen};
}

inline Button goTo(const std::size_t moment, const std::string_view says, const bool isNow) {
  return {says, {.press = Press::goTo, .row = std::uint32_t(moment)}, isNow};
}

inline Button openGroup(const std::size_t line, const bool isOpen) {
  return {isOpen ? "\u25be" : "\u25b8", {.press = Press::openGroup, .row = std::uint32_t(line)}};
}

inline Button openMenu(const Menu menu, const std::string_view name, const bool isOpen) {
  return {name, {.press = Press::openMenu, .menu = menu}, isOpen};
}

inline Button widenMenus(const bool isWide) { return {isWide ? "\u00ab" : "\u00bb", {.press = Press::widenMenus}}; }

inline Button switchDay(const bool isDay, const bool isWide) {
  // INFO: A moon, or a sun that \ufe0e keeps from being a coloured picture.
  const auto sign = isDay ? "\u263e" : "\u2600\ufe0e";
  return {isWide ? (isDay ? "Night" : "Day") : sign, {.press = Press::switchDay}};
}

inline Button removeOrConfirm(const Event remove, const std::optional<Event>& toConfirm) {
  return {toConfirm == remove ? "Really remove" : "Remove", remove};
}

inline Button goToPlace(const Place place, const std::string_view says) {
  return {says, {.press = Press::goToSentence, .place = place, .row = place.sentence + 1}};
}

inline Button goToSentence(const std::uint32_t number, const std::string_view says) {
  return {says, {.press = Press::goToSentence, .row = number}};
}

inline constexpr Button kCloseAnnotations{kCross, {.press = Press::openMenu, .menu = Menu::annotations}};

inline Button removeTreebank(const std::uint32_t at) { return {"Remove", {.press = Press::removeTreebank, .row = at}}; }

inline constexpr Button kOpenPasted{"Open", {.press = Press::openPasted}};

inline Button openBook(const std::uint32_t book, const std::string_view title, const bool isOpen) {
  return {title, {.press = Press::openBook, .row = book}, isOpen};
}

inline Button downloadBook(const std::uint32_t book) { return {"Download", {.press = Press::download, .row = book}}; }

inline Button removeBook(const std::uint32_t book, const std::optional<Event>& toConfirm) {
  return removeOrConfirm({.press = Press::removeBook, .row = book}, toConfirm);
}

inline constexpr Button kNewCard{"New card", {.press = Press::newCard}};

inline Button changeCard(const std::uint32_t deck, const std::uint32_t card, const std::string_view name) {
  return {name, {.press = Press::changeCard, .row = deck, .card = card}};
}

inline Button downloadCards(const std::uint32_t deck, const std::uint32_t card) {
  return {"Download", {.press = Press::downloadCards, .row = deck, .card = card}};
}

inline Button removeCards(const std::uint32_t deck, const std::uint32_t card, const std::optional<Event>& toConfirm) {
  return removeOrConfirm({.press = Press::removeCards, .row = deck, .card = card}, toConfirm);
}

inline constexpr Button kSaveCard{"Save", {.press = Press::saveCard}};
inline constexpr Button kSaveCopy{"Save as another", {.press = Press::saveCopy}};

inline Button closeCard(const bool isAskingToClose) {
  return {isAskingToClose ? "Really close" : kCross, {.press = Press::closeCard}};
}

inline Button pickPart(const std::uint32_t part, const bool isPicked) {
  return {partName(part), {.press = Press::pickPart, .row = part}, isPicked, stylesOf(Style::siteLift)};
}

inline Button turnPart(const Slot slot, const std::uint32_t part, const std::string_view label) {
  return {label, {.press = Press::turnPart, .row = part, .slot = slot}};
}

inline Button takePart(const Slot slot, const std::uint32_t part) {
  return {kCross, {.press = Press::takePart, .row = part, .slot = slot}};
}

inline Button setEffect(const Effect effect, const Effect chosen) {
  const auto label = effect == Effect::either ? "ask me" : nameOf(effect);
  return {label, {.press = Press::setEffect, .row = std::uint32_t(effect)}, effect == chosen};
}

inline Button setArch(const Arch arch, const Arch chosen) {
  const auto label = arch == Arch::none ? "none" : arch == Arch::over ? "over" : "under";
  return {label, {.press = Press::setArch, .row = std::uint32_t(arch)}, arch == chosen};
}

inline Button setDeck(const std::uint32_t deck, const std::string_view name, const std::string_view chosen) {
  return {name, {.press = Press::setDeck, .row = deck}, name == chosen};
}

} // namespace Site::buttons

namespace Site {

inline std::string_view nameOf(const Menu menu) {
  switch (menu) {
    case Menu::none:
      return {};
    case Menu::addText:
      return "Add text";
    case Menu::library:
      return "Books";
    case Menu::decks:
      return "Decks";
    case Menu::annotations:
      return "Annotations";
    case Menu::help:
      return "Help";
  }
  return {};
}

inline void filePicker(Page& page, const std::uint32_t parent, const Screen& screen) {
  add(page, parent, {.kind = Kind::file, .event = putEvent(page, {.press = Press::pickFile})});
  for (const auto part : std::views::split(screen.fileNotice, '\n'))
    textLine(page, parent, std::string_view{part}, stylesOf(Style::dim));
}

inline void waysToAddText(Page& page, const std::uint32_t parent, const Screen& screen) {
  textLine(page, parent, "Paste a text");
  add(page, parent,
      {.kind = Kind::textarea,
       .text = putText(page, screen.pasted),
       .event = putEvent(page, {.press = Press::writePasted})});
  button(page, parent, buttons::kOpenPasted);

  textLine(page, parent, "Or add a .txt or .book file");
  filePicker(page, parent, screen);
}

inline std::string aboutBook(const Sager::Shelved& book) {
  const std::string author{book.about.author};
  if (book.sentences == 0)
    return author;

  const auto count = std::to_string(book.sentences);
  const auto howFar = book.at != 0 ? std::to_string(book.at) + " of " + count
                                   : count + (book.sentences == 1 ? " sentence" : " sentences");
  return author.empty() ? howFar : author + " \u00b7 " + howFar;
}

inline void link(Page& page, const std::uint32_t parent, const std::string_view placeAndLabel) {
  add(page, parent, {.kind = Kind::a, .text = putText(page, std::string{placeAndLabel})});
}

// NOTE: The licence asks for all of this: the source, the licence itself and what was changed.
inline void creditOfPerseus(Page& page, const std::uint32_t parent) {
  const auto row = box(page, parent, stylesOf(Style::dim));
  span(page, row, "Text: ");
  link(page, row, "https://github.com/PerseusDL/canonical-latinLit Perseus");
  span(page, row, " \u00b7 ");
  link(page, row, "https://creativecommons.org/licenses/by-sa/4.0/ CC BY-SA 4.0");
  span(page, row, " \u00b7 split into sentences");
}

inline void bookRows(Page& page, const std::uint32_t parent, const Screen& screen) {
  if (screen.isForgetfulBrowser)
    textLine(page, parent,
             "iPhones, iPads and Safari clear a page after a week without a visit. To keep your books, download them.");

  for (std::uint32_t at = 0; at < screen.books.size(); ++at) {
    const auto& book = screen.books[at];
    if (isRemoved(book))
      continue;

    buttonRow(page, parent,
              {buttons::openBook(at, titleOf(book.text), screen.openedBook == at), buttons::downloadBook(at),
               buttons::removeBook(at, screen.removalToConfirm)});
    const auto shelved = Sager::shelvedOf(book.text);
    if (const auto about = aboutBook(shelved); !about.empty())
      textLine(page, parent, about, stylesOf(Style::dim));
    if (shelved.about.source.starts_with("Perseus Digital Library"))
      creditOfPerseus(page, parent);
  }
}

inline void deckRows(Page& page, const std::uint32_t parent, const Screen& screen, const std::uint32_t at) {
  const auto& deck = screen.decks[at];
  const auto row = box(page, parent, stylesOf(Style::siteButtons));
  textLine(page, row, deck.name, stylesOf(Style::name));
  button(page, row, buttons::downloadCards(at, kNone));
  button(page, row, buttons::removeCards(at, kNone, screen.removalToConfirm));

  for (std::uint32_t card = 0; card < deck.cards.size(); ++card) {
    const auto& own = deck.cards[card];
    const auto name = own.name + (isFoundByName(screen.decks, own) ? "" : ", another card has this name");
    buttonRow(page, parent,
              {buttons::changeCard(at, card, name), buttons::downloadCards(at, card),
               buttons::removeCards(at, card, screen.removalToConfirm)});
  }
}

inline void allDecks(Page& page, const std::uint32_t parent, const Screen& screen) {
  button(page, parent, buttons::kNewCard);
  for (std::uint32_t deck = 0; deck < screen.decks.size(); ++deck)
    if (!isRemoved(screen.decks[deck]))
      deckRows(page, parent, screen, deck);

  textLine(page, parent, "The site's own");
  const auto siteCards = box(page, parent, stylesOf(Style::rows));
  for (std::uint32_t card = 0; card < std::size(kSiteCards); ++card)
    button(page, siteCards, buttons::changeCard(kNone, card, kSiteCards[card].name));

  textLine(page, parent, "Add a .deck file");
  filePicker(page, parent, screen);
}

inline void helpLinks(Page& page, const std::uint32_t parent) {
  constexpr std::string_view links[] = {
      "documentation/reader/ Latin reader",
      "documentation/whitakerlib_api/ whitakerLib API",
      "documentation/ Main README",
      "documentation/codegen/ Codegen README",
  };
  for (const auto each : links)
    link(page, box(page, parent, {}), each);
}

inline void fillMenu(Page& page, const std::uint32_t parent, const Screen& screen) {
  switch (screen.menu) {
    case Menu::none:
    case Menu::annotations:
      return;

    case Menu::addText:
      return waysToAddText(page, parent, screen);
    case Menu::library:
      return bookRows(page, parent, screen);
    case Menu::decks:
      return allDecks(page, parent, screen);
    case Menu::help:
      return helpLinks(page, parent);
  }
}

inline void menu(Page& page, const std::uint32_t parent, const Screen& screen, const Menu menu,
                 const std::string_view label) {
  const auto hold = box(page, parent, stylesOf(Style::siteHold));
  const bool isOpen = screen.menu == menu;
  button(page, hold, buttons::openMenu(menu, label, isOpen));
  if (!isOpen)
    return;

  const auto at = box(page, hold, stylesOf(Style::siteMenu));
  textLine(page, at, nameOf(menu), stylesOf(Style::head));
  fillMenu(page, at, screen);
}

} // namespace Site
