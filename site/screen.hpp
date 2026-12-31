#pragma once

#include "choices.hpp"
#include "deck.hpp"
#include "find_single_word.hpp"
#include "loaded_treebank.hpp"
#include "making.hpp"
#include "page_nodes.hpp"
#include "reading_place.hpp"
#include "user_storage.hpp"

#include <sager.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace Site {

struct TextWord {
  std::string spelling{};
  std::string name{};
  std::string gloss{};
  bool isKnown{};
};

struct TextSentence {
  std::vector<TextWord> words{};
  // INFO: Before each word, and after the last, so one more than there are words.
  std::vector<std::string> between{};
};

struct Answer {
  // INFO: A card on one word has that word twice.
  std::array<std::uint16_t, 2> words{};
  std::uint16_t taken{};
  Effect effect{};
};
static_assert(Sager::kMostWords <= 0xffff && 2 * Sager::kMostOfOneWord <= 0xffff);

struct Heading {
  std::uint32_t word{};
  std::string meaning{};
};

struct AnswerRow {
  std::size_t answer{};
  std::string meaning{};
  std::size_t removed{};
};

struct Held {
  Card card{};
  // INFO: In the order of their second word, and then their first.
  std::vector<Answer> answers{};
  std::vector<Heading> headings{};
  std::vector<AnswerRow> rows{};
  std::optional<std::uint32_t> pickedSecondWord{};

  std::optional<std::size_t> previewedAnswer{};
  std::vector<std::size_t> leftInPreview{};
};

inline bool isHolding(const Held& held) { return !held.card.name.empty(); }

struct Solving {
  // INFO: Closing the sentence on the page leaves it open in Sager.
  std::optional<std::uint32_t> openInSager{};
  bool isOpenOnPage{};
  Place pickedPlace{};

  std::vector<Choices> choices{};
  std::vector<Card> hand{};
  std::optional<std::string> glossDraft{};
  std::optional<std::size_t> unfoldedGroup{};
  std::string refusal{};
};

struct TerminalEntry {
  bool isCommand{};
  std::string text{};
};

struct Terminal {
  std::vector<TerminalEntry> entries{};
  std::string typed{};
  std::vector<std::string> typedBefore{};
  // INFO: Where the arrow keys are in typedBefore. At its end is the new line.
  std::size_t recalledAt{};
  std::string newLine{};
};

struct Download {
  std::string name{};
  std::string text{};
};

enum class Scroll : std::uint8_t {
  stay,
  top,
  sentence,
};

// NOTE: Too large for the stack.
struct Screen {
  UserStorage storage{};
  std::vector<Sager::Book> books{};
  std::uint32_t openedBook{kNone};
  bool areBooksKept{true};
  bool isForgetfulBrowser{};
  std::vector<Deck> decks{};

  std::vector<LoadedTreebank> treebanks{};
  bool areTreebanksChanged{};
  bool areTreebanksKept{true};

  Sager::Session session{};
  std::vector<TextSentence> sentences{};
  std::unordered_map<std::uint32_t, Page> closedParagraphs{};
  Solving solving{};
  Held held{};
  Terminal terminal{};
  SingleWord singleWord{};
  std::optional<Making> making{};

  Menu menu{};
  Tab tab{Tab::cards};
  bool isPanelOpen{};
  bool areMenusWide{};
  bool isDay{};
  Scroll scroll{};
  Place readFrom{};
  std::uint32_t percentRead{};
  PlaceInBooks places{};

  std::string pasted{};
  std::string fileNotice{};
  std::optional<Event> removalToConfirm{};
  std::optional<Download> download{};
};

inline bool isRemoved(const Sager::Book& book) { return book.text.empty(); }

inline bool isBookOpen(const Screen& screen) { return screen.openedBook < screen.books.size(); }

template <typename AScreen> auto& bookOf(AScreen& screen) { return screen.books[screen.openedBook]; }

} // namespace Site
