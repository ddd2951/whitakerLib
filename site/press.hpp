#pragma once

#include "card_window.hpp"
#include "own_cards.hpp"
#include "page_nodes.hpp"
#include "shelf_of_books.hpp"
#include "solve.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace Site {

inline void addTextOrDeck(Screen& screen, const std::string_view text, const Sager::About& about) {
  if (isDeck(text))
    addDeck(screen, deckIn(text));
  else
    addBook(screen, text, about, true);
}

inline void addTreebank(Screen& screen, const std::string& name, std::string file) {
  screen.fileNotice.clear();
  auto loaded = loadTreebank(name, std::move(file), bookOf(screen).text);
  if (!loaded) {
    screen.fileNotice = "This isn't a treebank.";
    return;
  }
  const auto same = std::ranges::find(screen.treebanks, name, &LoadedTreebank::name);
  if (same == screen.treebanks.end())
    screen.treebanks.push_back(std::move(*loaded));
  else
    *same = std::move(*loaded);
  screen.areTreebanksChanged = true;
}

inline void removeTreebank(Screen& screen, const std::uint32_t at) {
  if (at >= screen.treebanks.size())
    return;
  screen.treebanks.erase(screen.treebanks.begin() + at);
  screen.areTreebanksChanged = true;
}

inline void openPasted(Screen& screen) {
  if (const auto why = Sager::whyUnclean(screen.pasted); !why.empty()) {
    screen.fileNotice = "Could not open the text, as " + why + '.';
    return;
  }

  const auto text = Sager::plainTextOf(screen.pasted);
  const auto name = nameForPasted(text);
  addTextOrDeck(screen, text, {.name = name});
  const bool isAdded = screen.menu != Menu::addText;
  if (isAdded)
    screen.pasted.clear();
}

inline void pickWord(Screen& screen, const Place place) {
  auto& solving = screen.solving;
  const bool isOpenAlready = solving.isOpenOnPage && solving.pickedPlace == place;
  solving.isOpenOnPage = !isOpenAlready || isHolding(screen.held);
  solving.pickedPlace = place;
  screen.held = {};

  openSentence(screen, place.sentence);
  if (const auto* const word = pickedWord(screen)) {
    run(screen, "select " + word->name);
    feed(screen.singleWord, screen.books, word->spelling);
  }
}

inline void goToOccurrence(Screen& screen, const Occurrence& to) {
  if (screen.openedBook != to.book && !openBook(screen, to.book))
    return;
  screen.held = {};
  screen.places.erase(to.book);
  goOnReading(screen, {.sentence = to.place.sentence}, to.place);
}

inline void writeSense(Screen& screen, const std::string_view sense, const std::uint32_t entry) {
  writeGloss(screen, sense);
  // INFO: Who knows the sense knows the entry.
  const bool isWritten = screen.solving.refusal.empty();
  if (isWritten && rowsLeftOfPicked(screen, Side::entry) > 1)
    runOnRow(screen, "keep", Side::entry, entry);
}

inline void holdCard(Screen& screen, const std::uint32_t at) {
  if (at >= screen.solving.hand.size())
    return;

  const auto name = screen.solving.hand[at].name;
  const bool wasHeld = screen.held.card.name == name;
  screen.held = {};
  if (wasHeld)
    return;

  addToTerminal(screen, {.isCommand = true, .text = "fits " + name});
  screen.held.card.name = name;
  findAnswers(screen);
}

inline void playAnswer(Screen& screen, const std::uint32_t at) {
  if (at >= screen.held.answers.size())
    return;

  const auto line = playLine(screen, screen.held.answers[at]);
  screen.held = {};
  run(screen, line);
}

inline void goToStep(Screen& screen, const std::size_t step) {
  const auto& now = screen.session.history.now;
  const auto before = now;
  run(screen, "go " + std::to_string(step));
  if (now == before)
    return;

  const bool isBack = now < before;
  const auto steps = isBack ? before - now : now - before;
  std::string said = now == 0 ? "back to the start, " : "";
  said += std::to_string(steps) + (steps == 1 ? " step" : " steps") + (isBack ? " undone" : " done again");
  addToTerminal(screen, {.text = std::move(said)});
}

inline void foldOrUnfoldGroup(Screen& screen, const std::size_t group) {
  auto& unfolded = screen.solving.unfoldedGroup;
  unfolded = unfolded == group ? std::nullopt : std::optional{group};
}

inline void press(Screen& screen, const Page& page, const Event event, const bool byFinger) {
  if (byFinger && event.tap == Tap::look && previewAnswer(screen, event.row))
    return;

  if (event.press == Press::writeGloss)
    screen.solving.glossDraft.reset();
  screen.solving.refusal.clear();
  if (!keepDraft(screen))
    return;
  const bool isConfirmed = std::exchange(screen.removalToConfirm, std::nullopt) == event;

  switch (event.press) {
    case Press::stay:
    case Press::pickFile:
    case Press::writeLines:
    case Press::writePasted:
      return;

    case Press::pickWord:
      return pickWord(screen, event.place);
    case Press::minimiseSentence:
      screen.solving.isOpenOnPage = false;
      screen.held = {};
      return;

    case Press::chooseRow:
      if (rowsLeftOfPicked(screen, event.side) > 1)
        runOnRow(screen, "keep", event.side, event.row);
      return;
    case Press::crossRow:
      return runOnRow(screen, "remove", event.side, event.row);
    case Press::writeGloss:
      if (event.text < page.texts.size())
        writeSense(screen, page.texts[event.text], event.row);
      return;

    case Press::holdCard:
      return holdCard(screen, event.row);
    case Press::askWord:
      return foldOrUnfold(screen, event.place.word);
    case Press::play:
      return playAnswer(screen, event.row);
    case Press::putBack:
      screen.held = {};
      return;

    case Press::minimise:
      screen.isPanelOpen = false;
      return;
    case Press::openTab:
      screen.tab = event.tab;
      screen.isPanelOpen = true;
      return;
    case Press::goTo:
      screen.held = {};
      return goToStep(screen, event.row);
    case Press::openGroup:
      return foldOrUnfoldGroup(screen, event.row);

    case Press::findSingleWord:
      if (const auto to = press(screen.singleWord, screen.books, event))
        goToOccurrence(screen, *to);
      return;

    case Press::openMenu:
      screen.menu = screen.menu == event.menu ? Menu::none : event.menu;
      screen.fileNotice.clear();
      return;
    case Press::widenMenus:
      screen.areMenusWide = !screen.areMenusWide;
      return;
    case Press::switchDay:
      screen.isDay = !screen.isDay;
      return;

    case Press::openPasted:
      return openPasted(screen);
    case Press::openBook:
      openBook(screen, event.row);
      return;
    case Press::download:
      if (event.row < screen.books.size()) {
        const auto& text = screen.books[event.row].text;
        screen.download = Download{.name = std::string{titleOf(text)} + ".book", .text = text};
      }
      return;
    case Press::removeBook:
      if (!isConfirmed) {
        screen.removalToConfirm = event;
        return;
      }
      removeBook(screen, event.row);
      screen.menu = Menu::library;
      return;
    case Press::removeTreebank:
      return removeTreebank(screen, event.row);
    case Press::goToSentence:
      screen.menu = Menu::none;
      return goToOccurrence(
          screen, {.book = screen.openedBook, .place = {.sentence = event.row - 1, .word = event.place.word}});
    case Press::newCard:
      return openCardWindow(screen, {});
    case Press::changeCard:
      return changeCard(screen, event.row, event.card);
    case Press::downloadCards:
      if (const auto deck = deckToDownload(screen, event.row, event.card); !isRemoved(deck))
        screen.download = Download{.name = deck.name + ".deck", .text = textOf(deck)};
      return;
    case Press::removeCards:
      if (!isConfirmed) {
        screen.removalToConfirm = event;
        return;
      }
      return removeCards(screen, event.row, event.card);

    case Press::saveCard:
    case Press::saveCopy:
    case Press::closeCard:
    case Press::nameCard:
    case Press::pickPart:
    case Press::liftPart:
    case Press::putPart:
    case Press::takePart:
    case Press::turnPart:
    case Press::setEffect:
    case Press::setArch:
    case Press::setDeck:
      if (screen.making)
        pressInWindow(screen, event);
      return;
  }
}

} // namespace Site
