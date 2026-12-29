#pragma once

#include "choices.hpp"
#include "page_nodes.hpp"

#include <sager.hpp>
#include <whitaker.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// INFO: The box where a reader types a word, and the window under it.
namespace Site {

using Books = std::vector<Sager::Book>;

struct Occurrence {
  std::uint32_t book{};
  Place place{};
};

struct FoundSentence {
  Occurrence first{};
  std::string text{};
  std::vector<Sager::WordAt> words{};
};

struct Piece {
  std::string text{};
  whitaker::PieceKind kind{};
  std::uint16_t addon{};
  friend bool operator==(const Piece&, const Piece&) = default;
};

struct TakenApart {
  std::vector<Piece> pieces{};
  // INFO: As amasti, which is found as amavisti.
  bool isShortened{};
  friend bool operator==(const TakenApart&, const TakenApart&) = default;
};

struct FoundEntry {
  Entry entry{};
  std::string inPlainWords{};
  std::vector<TakenApart> takenApart{};
  // INFO: Nominative plural and accusative plural are one form here, "Nominative, Accusative" and "plural".
  std::vector<Form> forms{};
  latin::Frequency frequency{};
  bool isGuessed{true};
};

// INFO: A guess is found only by spelling the word another way, or by taking a prefix or a suffix off. A typo can be
//  found that way too.
enum class Known : std::uint8_t {
  no,
  guessed,
  yes,
};

struct Suggestions {
  std::vector<std::string> inYourBook{};
  std::vector<std::string> fromWords{};
};

struct FoundWord {
  std::string spelling{};
  Known known{};
  std::vector<FoundEntry> entries{};
  Suggestions didYouMean{};
  // INFO: Looked for when they are asked for, as that reads every book.
  std::optional<std::vector<FoundSentence>> sentences{};
  // INFO: None while they are folded.
  std::size_t sentencesShown{};
};

struct SingleWord {
  std::string typed{};
  // INFO: None while the window is closed.
  std::optional<FoundWord> found{};
  std::vector<std::string> foundBefore{};
};

// INFO: A word was picked in the text. It goes into the box, and is looked up when the window is open.
void feed(SingleWord& single, const Books& books, std::string_view word);

// INFO: One of its own buttons was pressed. Returns a place when the button leads to one.
std::optional<Occurrence> press(SingleWord& single, const Books& books, const Event& event);

void booksChanged(SingleWord& single, const Books& books);

void draw(Page& page, std::uint32_t parent, const SingleWord& single, const Books& books, const Occurrence& open);

} // namespace Site
