#pragma once

#include "line.hpp"
#include "text.hpp"
#include "world.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Sager {

enum class Ran : std::uint8_t {
  ok,
  notPlainText,
  noSuchCommand,
  noWords,
  tooLong,
  outOfMemory,
  noSuchOption,
  tooManyLinks,
  doesNotFit,
  emptyGroup,
  noGroup,
  noBook,
  noMoreSentences,
  brokenWork,
  notDone,
};

inline std::string_view saidOf(const Ran ran) {
  switch (ran) {
    case Ran::ok:
      return {};
    case Ran::notPlainText:
      return "there is something in it that is not plain text";
    case Ran::noSuchCommand:
      return "no such command";
    case Ran::noWords:
      return "no words";
    case Ran::tooLong:
      return "too long";
    case Ran::outOfMemory:
      return "out of memory";
    case Ran::noSuchOption:
      return "no such option";
    case Ran::tooManyLinks:
      return "too many words are linked in this sentence";
    case Ran::doesNotFit:
      return "does not fit";
    case Ran::emptyGroup:
      return "the group has nothing in it yet";
    case Ran::noGroup:
      return "no group is open";
    case Ran::noBook:
      return "no book is open, start with: sager my.book";
    case Ran::noMoreSentences:
      return "no more sentences that way";
    case Ran::brokenWork:
      return "a line under this sentence does not run, mend it in the file first";
    case Ran::notDone:
      return "a group ends with done";
  }
  return {};
}

inline std::string saidOfWords(const Passage& passage, std::string_view words) {
  words = words.substr(0, words.find('['));

  while (!words.empty()) {
    auto [name, rest] = nameAndRest(words);
    if (takeWord(passage, words))
      continue;

    if (takeNumber(rest) || !wordNamed(passage, name, 2))
      break;

    return "there is more than one " + std::string{name} + ", say which, as in: " + std::string{name} + " 2";
  }

  return std::string{saidOf(Ran::noSuchOption)};
}

enum class Shown : std::uint8_t {
  words,
  manual,
  names,
  history,
  save,
  text,
};

enum class Asks : std::uint8_t {
  toLook,
  toOpen,
  toSelect,
  toChange,
};

struct Outcome {
  Ran ran{};
  Asks asks{};
  Shown shown{};
  NamedWords words{};
  // INFO: Where the text to show starts in the book.
  std::size_t sentence{};
  std::string_view helpWith{};
};

inline bool isNotOpened(const Outcome& outcome) { return outcome.asks == Asks::toOpen && outcome.ran != Ran::ok; }

inline constexpr std::string_view kStoppedHere = "stopped here, no line after this one is run";

} // namespace Sager
