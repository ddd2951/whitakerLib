#pragma once

#include "deck.hpp"
#include "first_book.hpp"
#include "reading_window.hpp"
#include "solve.hpp"

#include <sager.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace Site {

inline std::string_view titleOf(const std::string_view bookText) {
  const auto name = Sager::shelvedOf(bookText).about.name;
  return name.empty() ? "A text" : name;
}

// INFO: False, with the old one still open, when it cannot be shown.
inline bool openBook(Screen& screen, const std::uint32_t at) {
  if (at >= screen.books.size() || isRemoved(screen.books[at]))
    return false;

  const auto openedBefore = std::exchange(screen.openedBook, at);
  const auto numberLeftAt = Sager::shelvedOf(bookOf(screen).text).at;
  if (!showBook(screen)) {
    screen.openedBook = openedBefore;
    screen.fileNotice = "There are no words in it.";
    return false;
  }

  if (openedBefore != at) {
    screen.treebanks.clear();
    screen.areTreebanksKept = true;
  }
  Sager::close(screen.session);
  screen.solving = {};
  screen.held = {};
  screen.scroll = Scroll::top;
  screen.readFrom = {.sentence = numberLeftAt == 0 ? 0 : numberLeftAt - 1};
  screen.fileNotice.clear();
  screen.menu = Menu::none;

  const auto place = placeInBook(screen.places, at);
  goOnReading(screen, place.top, place.open);
  return true;
}

inline std::string_view endingOf(const std::string_view fileName) {
  constexpr std::size_t kLongestEnding = 5;
  const auto dot = fileName.rfind('.');
  if (dot == fileName.npos)
    return {};

  const auto afterDot = fileName.substr(dot + 1);
  const bool isEnding = afterDot.size() <= kLongestEnding && std::ranges::all_of(afterDot, [](const char letter) {
                          return Sager::isLetter(std::uint8_t(letter)) || (letter >= '0' && letter <= '9');
                        });
  return isEnding ? fileName.substr(dot) : std::string_view{};
}

// NOTE: Never the file's name, which can have a person's in it, as these lines are to be sent.
inline void refuseFile(Screen& screen, const std::string_view name, const std::size_t size,
                       const std::string_view why) {
  const auto ending = endingOf(name);
  screen.fileNotice = "Could not open the file.";
  screen.fileNotice += "\nformat: " + std::string{ending.empty() ? "not said" : ending};
  screen.fileNotice += ", " + std::to_string(size) + " bytes";
  screen.fileNotice += "\nreason: " + std::string{why};
  screen.fileNotice += "\nShould this have worked? Copy these lines and send them to ddd2951.github@gmail.com";
}

inline std::string nameForPasted(const std::string_view text) {
  constexpr std::size_t kLongestName = 40;
  const auto line = Sager::lineOf(text, Sager::spaceAt(text, 0).end);
  if (line.size() <= kLongestName)
    return std::string{line};

  const auto lastSpace = line.rfind(' ', kLongestName);
  return lastSpace == line.npos ? std::string{} : std::string{line.substr(0, lastSpace)} + "\u2026";
}

inline void addClosedBook(Screen& screen, std::string text, const bool isChanged) {
  screen.books.push_back({.text = std::move(text), .isChanged = isChanged});
}

inline void addBook(Screen& screen, const std::string_view text, const Sager::About& about, const bool isChanged) {
  addClosedBook(screen, Sager::isBook(text) ? std::string{text} : Sager::writeBook(about, text), isChanged);

  const auto last = std::uint32_t(screen.books.size() - 1);
  if (!openBook(screen, last))
    screen.books.pop_back();
  booksChanged(screen.singleWord, screen.books);
}

inline void storeBooks(Screen& screen) {
  for (std::uint32_t at = 0; at < screen.books.size(); ++at) {
    auto& book = screen.books[at];
    if (!book.isChanged || screen.storage.keepBook(at, book.text))
      continue;

    book = {.text = std::string{screen.storage.book(at)}};
    booksChanged(screen.singleWord, screen.books);
    if (screen.openedBook == at)
      openBook(screen, at);

    // NOTE: After the book is opened, as that clears what was said.
    screen.solving.refusal = "The last change was not saved, as other work in the book would have been lost. "
                             "The book is as it was before it.";
    addToTerminal(screen, {.text = screen.solving.refusal});
  }
}

inline void addFirstBook(Screen& screen) { addBook(screen, kFirstBook, {}, true); }

inline void removeBook(Screen& screen, const std::uint32_t at) {
  if (at >= screen.books.size() || isRemoved(screen.books[at]))
    return;

  // INFO: It counts as changed, so the browser takes it away too.
  screen.storage.removeBook(at);
  screen.books[at] = {.isChanged = true};
  booksChanged(screen.singleWord, screen.books);
  if (screen.openedBook != at)
    return;

  for (std::uint32_t other = 0; other < screen.books.size(); ++other)
    if (openBook(screen, other))
      return;
  addFirstBook(screen);
}

} // namespace Site
