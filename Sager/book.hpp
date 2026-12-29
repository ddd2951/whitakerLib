#pragma once

#include "line.hpp"
#include "text.hpp"
#include "world.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Sager {

struct ShortWord {
  std::string_view written{};
  std::string_view name{};
};

// INFO: It was very considerate of the Romans to share so few first names that they fit in 5 bits.
inline constexpr ShortWord kPraenomina[] = {
    {"A", "Aulus"},      {"Ap", "Appius"},  {"App", "Appius"}, {"C", "Gaius"},     {"Cn", "Gnaeus"},
    {"D", "Decimus"},    {"L", "Lucius"},   {"M", "Marcus"},   {"M'", "Manius"},   {"M’", "Manius"},
    {"Mam", "Mamercus"}, {"N", "Numerius"}, {"P", "Publius"},  {"Q", "Quintus"},   {"Ser", "Servius"},
    {"Sex", "Sextus"},   {"Sp", "Spurius"}, {"T", "Titus"},    {"Ti", "Tiberius"}, {"Tib", "Tiberius"},
};

inline constexpr ShortWord kDays[] = {
    {"K", "Kalendae"}, {"Kal", "Kalendae"}, {"Kalend", "Kalendae"}, {"Non", "Nonae"}, {"Id", "Idus"},
};

inline constexpr ShortWord kMonths[] = {
    {"Ian", "Ianuarius"},    {"Ianuar", "Ianuarius"}, {"Feb", "Februarius"},   {"Febr", "Februarius"},
    {"Mart", "Martius"},     {"Apr", "Aprilis"},      {"April", "Aprilis"},    {"Mai", "Maius"},
    {"Iun", "Iunius"},       {"Quint", "Quintilis"},  {"Quinct", "Quintilis"}, {"Iul", "Iulius"},
    {"Sext", "Sextilis"},    {"Aug", "Augustus"},     {"Sept", "September"},   {"Oct", "October"},
    {"Octobr", "October"},   {"Nov", "November"},     {"Novembr", "November"}, {"Dec", "December"},
    {"Decembr", "December"},
};

inline bool endsInWord(const std::string_view text, const std::string_view word) {
  if (!text.ends_with(word))
    return false;

  const auto wordAt = text.size() - word.size();
  auto before = wordAt;
  while (before > 0 && (std::uint8_t(text[--before]) & 0xc0) == 0x80)
    ;
  const auto letter = codePointAt(text, before).value;
  return wordAt == 0 || (!isLetter(letter) && !isCommonMark(letter));
}

template <std::size_t Count> bool endsInOneOf(const ShortWord (&table)[Count], const std::string_view text) {
  return std::ranges::any_of(table, [&](const ShortWord& each) { return endsInWord(text, each.written); });
}

template <std::size_t Count> bool startsWithOneOf(const ShortWord (&table)[Count], const std::string_view text) {
  return std::ranges::any_of(table, [&](const ShortWord& each) { return text.starts_with(each.written); });
}

inline constexpr std::string_view kSpace = " \t\r\n";

struct SpaceAt {
  std::size_t end{};
  std::ptrdiff_t newLines{};
};

inline SpaceAt spaceAt(const std::string_view text, const std::size_t at) {
  const auto end = std::min(text.find_first_not_of(kSpace, at), text.size());
  return {.end = end, .newLines = std::ranges::count(text.substr(at, end - at), '\n')};
}

inline bool isNewParagraph(const SpaceAt space) { return space.newLines > 1; }

inline bool startsSmall(const std::string_view text) {
  const auto word = nextWord(text, 0);
  return word && text[word->begin] >= 'a' && text[word->begin] <= 'z';
}

inline bool endsAtParagraph(const std::string_view sentence, const bool isOwnLine, const std::string_view next) {
  if (sentence.ends_with(',') || sentence.ends_with(';') || sentence.ends_with(':'))
    return false;
  return isOwnLine || !startsSmall(next);
}

inline bool startsWithNumeral(const std::string_view text) {
  const auto word = text.substr(0, text.find_first_of(kSpace));
  return !word.empty() && word.find_first_not_of("ivxIVX") == word.npos;
}

// INFO: Non. can also be the word, and a month the last word of its sentence, so what comes next decides.
inline bool isWrittenShort(const std::string_view word, const std::string_view next) {
  if (endsInOneOf(kPraenomina, word))
    return true;
  if (endsInOneOf(kDays, word))
    return startsSmall(next) || startsWithOneOf(kMonths, next);
  if (endsInOneOf(kMonths, word))
    return startsSmall(next);

  if (endsInWord(word, "a"))
    return next.starts_with("d.");
  if (endsInWord(word, "d"))
    return startsWithNumeral(next);
  if (endsInWord(word, "S"))
    return next.starts_with("C.") || next.starts_with("P.") || next.starts_with("D.");
  if (endsInWord(word, "R"))
    return startsSmall(next);
  return (endsInWord(word, "pr") || endsInWord(word, "prid")) && startsWithOneOf(kDays, next);
}

inline bool endsInFullStop(const std::string_view word, const std::string_view rest) {
  std::size_t endOfLetters = 0;
  for (std::size_t at = 0; at < word.size();) {
    const auto [point, length] = codePointAt(word, at);
    at += length;
    if (isLetter(point) || isCommonMark(point) || (point >= '0' && point <= '9'))
      endOfLetters = at;
  }

  const auto marks = word.substr(endOfLetters);
  const auto next = rest.substr(spaceAt(rest, 0).end);
  // INFO: The stop of a shortened name can stand inside a bracket, as in [et P.] M. Pisone.
  const auto unclosed = word.substr(0, word.find_last_not_of(")]") + 1);
  const auto shortMarks = unclosed.substr(std::min(endOfLetters, unclosed.size()));
  const bool canBeShort = shortMarks == "." || shortMarks == "'." || shortMarks == "’.";
  if (canBeShort && isWrittenShort(unclosed.substr(0, unclosed.size() - 1), next))
    return false;

  // INFO: Not after ." too, as a verse can start small there.
  const bool isAsked = marks.find_first_of("?!") != marks.npos || marks.contains("…");
  const bool endsInStop = marks.ends_with('.') || marks.ends_with('?') || marks.ends_with('!') || marks.ends_with("…");
  const bool canGoOn = marks.ends_with(',') || marks.ends_with(')') || (isAsked && !endsInStop);
  if (canGoOn && startsSmall(next))
    return false;
  return isAsked || marks.contains('.');
}

inline bool startsParagraph(const std::string_view text, const std::size_t begin) {
  const auto before = text.substr(0, begin);
  const auto last = before.find_last_not_of(kSpace);
  return last == before.npos || isNewParagraph(spaceAt(before, last + 1));
}

// NOTE: Two sentences with no space between them are one, so that nothing of the text is lost in a book.
inline std::size_t endOfSentence(const std::string_view text, const std::size_t begin) {
  bool isOwnLine = startsParagraph(text, begin);

  for (auto at = begin; at < text.size();) {
    const auto end = std::min(text.find_first_of(kSpace, at), text.size());
    if (endsInFullStop(text.substr(at, end - at), text.substr(end)))
      return end;

    const auto space = spaceAt(text, end);
    if (isNewParagraph(space) && endsAtParagraph(text.substr(begin, end - begin), isOwnLine, text.substr(space.end)))
      return end;

    isOwnLine = isOwnLine && space.newLines == 0;
    at = space.end;
  }
  return text.size();
}

struct About {
  std::string_view name{};
  std::string_view author{};
  std::string_view source{};
  std::string_view revision{};
  std::string_view licence{};
  std::string_view format{};
};

inline std::size_t sentencesIn(const std::string_view text) {
  std::size_t count = 0;
  for (auto at = spaceAt(text, 0).end; at < text.size(); at = spaceAt(text, endOfSentence(text, at)).end)
    ++count;
  return count;
}

inline std::string rejoined(const std::string_view text, const auto& between) {
  std::string out{};
  for (auto at = spaceAt(text, 0).end; at < text.size();) {
    const auto end = std::min(text.find_first_of(kSpace, at), text.size());
    const auto space = spaceAt(text, end);
    out += text.substr(at, end - at);
    if (space.end < text.size())
      out += between(space);
    at = space.end;
  }
  return out;
}

inline std::string aboutLine(const std::string_view name, const std::string_view says) {
  const auto line = rejoined(says, [](const SpaceAt) { return " "; });
  return line.empty() ? "" : std::string{name} + ' ' + line + '\n';
}

inline std::string sentenceLine(const std::string_view sentence) {
  return "read " + rejoined(sentence, [](const SpaceAt space) {
           return space.newLines == 0 ? " " : space.newLines == 1 ? " / " : " // ";
         });
}

inline std::string writeBook(const About& about, const std::string_view text) {
  std::string out{};
  out.reserve(text.size());

  out += aboutLine("book", about.name);
  out += aboutLine("author", about.author);
  out += aboutLine("source", about.source);
  out += aboutLine("revision", about.revision);
  const auto licence = aboutLine("licence", about.licence);
  out += licence.empty() ? "licence unknown\n" : licence;
  out += aboutLine("format", about.format);
  out += aboutLine("sentences", std::to_string(sentencesIn(text)));
  out += '\n';

  for (auto at = spaceAt(text, 0).end; at < text.size();) {
    const auto end = endOfSentence(text, at);
    const auto space = spaceAt(text, end);
    out += sentenceLine(text.substr(at, end - at));

    const bool isLast = space.end == text.size();
    out += isLast || space.newLines == 0 ? "\n" : space.newLines == 1 ? " /\n" : "\n\n";
    at = space.end;
  }
  return out;
}

struct Book {
  std::string text{};
  bool isChanged{};
};

inline bool isBook(const std::string_view text) { return after(lineOf(text, 0), "book").has_value(); }

inline constexpr std::string_view kNextRead = "\nread ";

inline std::optional<std::size_t> sentenceAfter(const std::string_view text, const std::size_t at) {
  const auto found = text.find(kNextRead, at);
  return found == text.npos ? std::nullopt : std::optional{found + 1};
}

inline std::optional<std::size_t> sentenceBefore(const std::string_view text, const std::size_t at) {
  const auto found = text.substr(0, at).rfind(kNextRead);
  return found == text.npos ? std::nullopt : std::optional{found + 1};
}

// INFO: The sentence itself, without the read before it.
inline std::string_view sentenceTextAt(const std::string_view text, const std::size_t at) {
  return lineOf(text, at).substr(kNextRead.size() - 1);
}

inline std::string_view blockFrom(const std::string_view text, const std::size_t begin) {
  auto end = begin;
  while (end < text.size()) {
    const auto line = lineOf(text, end);
    if (line.empty() || after(line, "read"))
      break;
    end = std::min(end + line.size() + 1, text.size());
  }
  return text.substr(begin, end - begin);
}

inline std::string_view linesAboutBook(const std::string_view text) { return blockFrom(text, 0); }

inline std::string_view workUnder(const std::string_view text, const std::size_t at) {
  return blockFrom(text, std::min(at + lineOf(text, at).size() + 1, text.size()));
}

inline std::string workOf(const History& history) {
  std::string out{};
  for (const auto& line : history.lines)
    out += line + '\n';
  if (history.now != history.lines.size())
    out += "go " + std::to_string(history.now) + '\n';
  return out;
}

inline std::string_view lineOrGroupOf(const std::string_view text, const std::size_t at) {
  const auto first = lineOf(text, at);
  if (!after(first, "group"))
    return first;

  std::size_t openGroups = 0;
  for (auto end = at; end < text.size();) {
    const auto line = lineOf(text, end);
    if (line.empty() || after(line, "read") || after(line, "go"))
      break;

    end += line.size();
    if (after(line, "group"))
      ++openGroups;
    if (line == "done" && --openGroups == 0)
      return text.substr(at, end - at);
    ++end;
  }
  return first;
}

template <typename Use> void forEachLineOrGroup(std::string_view lines, const Use& use) {
  while (!lines.empty()) {
    const auto line = lineOrGroupOf(lines, 0);
    use(line);
    lines.remove_prefix(std::min(line.size() + 1, lines.size()));
  }
}

inline std::size_t linesDone(const std::string_view work) {
  auto done = std::string_view::npos;
  forEachLineOrGroup(work, [&](const std::string_view line) {
    const auto rest = after(line, "go");
    const auto number = rest ? numbersIn(*rest) : std::nullopt;
    if (number && number->size() == 1)
      done = (*number)[0];
  });
  return done;
}

template <typename Use> void forEachLineDone(const std::string_view work, const Use& use) {
  const auto done = linesDone(work);
  std::size_t place = 0;
  forEachLineOrGroup(work, [&](const std::string_view line) {
    if (place++ < done)
      forEachLine(line, use);
  });
}

inline bool hasNothingToSolve(const std::string_view text, const std::size_t at) {
  const auto sentence = sentenceTextAt(text, at);
  if (!nextWord(sentence, 0))
    return true;

  bool isLeftOut = false;
  forEachLineDone(workUnder(text, at), [&](const std::string_view line) {
    if (line == "heading" || line == "ignore")
      isLeftOut = true;
  });
  return isLeftOut;
}

inline std::size_t startIn(const std::string_view text, const std::string_view piece) {
  return std::size_t(piece.data() - text.data());
}

// NOTE: The text can move, so no view of it is good after this, the piece included.
inline void replaceIn(Book& book, const std::string_view piece, const std::string_view with) {
  book.text.replace(startIn(book.text, piece), piece.size(), with);
  book.isChanged = true;
}

inline std::optional<std::size_t> sentenceNumbered(const std::string_view text, const std::size_t number) {
  if (number == 0)
    return std::nullopt;

  auto at = sentenceAfter(text, 0);
  for (std::size_t each = 1; at && each < number; ++each)
    at = sentenceAfter(text, *at);
  return at;
}

inline std::size_t sentencesUpTo(const std::string_view text, const std::size_t at) {
  std::size_t count = 0;
  for (auto each = sentenceAfter(text, 0); each && *each <= at; each = sentenceAfter(text, *each))
    ++count;
  return count;
}

// INFO: Empty where the line would go when the book has none.
inline std::string_view lineAbout(const std::string_view text, const std::string_view name) {
  const auto about = linesAboutBook(text);
  auto out = text.substr(about.size(), 0);
  forEachLine(about, [&](const std::string_view line) {
    if (after(line, name))
      out = text.substr(startIn(text, line), line.size() + 1);
  });
  return out;
}

struct Shelved {
  About about{};
  std::uint32_t at{};
  std::uint32_t sentences{};
};

struct AboutName {
  std::string_view name{};
  std::string_view About::* says{};
};

inline constexpr AboutName kAboutNames[] = {
    {"book", &About::name},         {"author", &About::author},   {"source", &About::source},
    {"revision", &About::revision}, {"licence", &About::licence}, {"format", &About::format},
};

inline Shelved shelvedOf(const std::string_view book) {
  Shelved out{};
  forEachLine(linesAboutBook(book), [&](const std::string_view line) {
    for (const auto& [name, says] : kAboutNames)
      if (const auto rest = after(line, name))
        out.about.*says = *rest;

    if (auto at = after(line, "at"))
      out.at = takeNumber(*at).value_or(0);
    if (auto sentences = after(line, "sentences"))
      out.sentences = takeNumber(*sentences).value_or(0);
  });
  return out;
}

} // namespace Sager
