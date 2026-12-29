#pragma once

#include "sager.hpp"

#include <latin_generated.hpp>
#include <whitaker.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "generated/manual_generated.inc"

namespace Sager {

inline std::string_view textBefore(const Passage& passage, const std::size_t word) {
  const auto begin = word == 0 ? 0 : std::size_t{passage.words[word - 1].at} + passage.words[word - 1].size;
  const auto end = word == passage.words.size() ? passage.text.size() : passage.words[word].at;
  return textOf(passage).substr(begin, end - begin);
}

inline std::size_t numberOfClause(const World& world, const std::size_t startOfPiece) {
  const auto firstPiece = rootOfClause(world, startOfPiece);

  std::size_t number = 1;
  for (std::size_t each = 0; each < firstPiece; ++each)
    if (world.clauseEnds[each] && !world.resumes[each])
      ++number;
  return number;
}

inline void printLineOfWord(const Session& session, const std::size_t word, std::ostream& out) {
  out << '[' << word << "] " << spellingOf(session.passage, word);
  if (const auto gloss = glossOf(session, word); !gloss.empty())
    out << "  \"" << gloss << '"';

  switch (session.world.skips[word]) {
    case Skip::none:
      out << "  " << session.world.live.countLeft(session.passage.words[word].readings) << '\n';
      break;
    case Skip::heading:
      out << "  heading\n";
      break;
    case Skip::ignored:
      out << "  ignored\n";
      break;
  }
}

inline void printArc(const Passage& passage, const ArcLink& arc, std::ostream& out) {
  out << (arc.isUnder ? "under " : "over ") << nameOfWord(passage, arc.first) << ' ' << nameOfWord(passage, arc.second)
      << '\n';
}

inline void printSentence(const Session& session, const NamedWords& marked, std::ostream& out) {
  const auto& passage = session.passage;
  const auto& world = session.world;

  std::vector<std::size_t> endsOfOpenClauses{};
  const auto indent = [&] { return std::string(3 * endsOfOpenClauses.size(), ' '); };

  for (std::size_t word = 0; word < passage.words.size(); ++word) {
    while (!endsOfOpenClauses.empty() && endsOfOpenClauses.back() < word)
      endsOfOpenClauses.pop_back();

    if (const auto end = world.clauseEnds[word]) {
      endsOfOpenClauses.push_back(*end);
      out << indent() << "clause " << numberOfClause(world, word) << '\n';
    }

    out << indent() << (std::ranges::contains(marked, word) ? '*' : ' ');
    printLineOfWord(session, word, out);
  }

  for (const auto& arc : visibleArcs(world))
    printArc(passage, arc, out);
}

inline void printChanges(const std::string_view before, const std::string_view now, std::ostream& out) {
  std::vector<std::string_view> linesBefore{};
  forEachLine(before, [&](const std::string_view line) { linesBefore.push_back(line); });
  std::ranges::sort(linesBefore);

  forEachLine(now, [&](const std::string_view line) {
    if (!std::ranges::binary_search(linesBefore, line))
      out << line << '\n';
  });
}

inline std::string formText(const latin::Analysis& grammar) {
  constexpr std::array<std::string_view, 4> persons = {"", "1st person", "2nd person", "3rd person"};

  std::string out{};
  const auto add = [&](const std::string_view word) {
    if (!out.empty() && !word.empty())
      out += ' ';
    out += word;
  };
  const auto addLabel = [&](const auto value) {
    const bool isSaid = std::to_underlying(value) != 0;
    add(isSaid ? latin::label(value) : "");
  };

  addLabel(grammar.part);

  addLabel(grammar.tense);
  addLabel(grammar.voice);
  addLabel(grammar.mood);
  add(persons[grammar.person.value]);

  addLabel(grammar.caseOf);
  addLabel(grammar.number);
  addLabel(grammar.gender);

  addLabel(grammar.comparison);
  addLabel(grammar.numeralSort);
  return out;
}

inline void printReading(const Passage& passage, const std::size_t word, const std::uint32_t reading,
                         std::ostream& out) {
  const auto id = whitaker::WordIndex{word};
  const auto detail = whitaker::detail(passage.result, id, reading);
  const auto dictionary = whitaker::dictionaryForm(passage.result, id, reading);

  const std::string_view entry{dictionary.text};
  const auto form = formText(detail.form.grammar);
  const auto part = std::string_view{form}.substr(0, form.find(' '));

  out << "    " << (entry.empty() ? part : entry) << '\n';
  out << "    " << form << '\n';
  out << "    " << detail.meaning << '\n';
}

inline void printReadings(const Session& session, const std::size_t at, std::ostream& out) {
  const auto& passage = session.passage;
  const auto readings = passage.words[at].readings;
  out << spellingOf(passage, at) << '\n';

  for (std::uint32_t reading = 0; reading < readings.count; ++reading) {
    const bool isLeft = session.world.live.isLeft(readings, reading);
    out << '[' << reading << ']' << (isLeft ? "" : " gone") << '\n';
    printReading(passage, at, reading, out);
  }
}

inline void printHistory(const History& history, std::ostream& out) {
  for (std::size_t each = 0; each < history.lines.size(); ++each) {
    const bool isAhead = each >= history.now;
    const std::string_view lineOrGroup = history.lines[each];
    const auto first = lineOf(lineOrGroup, 0);
    out << '[' << each + 1 << "] " << first << (isAhead ? "  ahead" : "") << '\n';

    if (first == lineOrGroup)
      continue;
    const auto rest = lineOrGroup.substr(first.size() + 1);
    const auto inside = rest.substr(0, rest.rfind('\n'));
    forEachLine(inside, [&](const std::string_view line) { out << "    " << line << '\n'; });
  }
}

inline void printSave(const Session& session, std::ostream& out) {
  if (session.passage.words.size() != 0)
    out << "read " << textOf(session.passage) << '\n';
  out << workOf(session.history);
}

inline void printWritten(const WrittenSentence& sentence, std::ostream& out) {
  const auto& [passage, glosses, skips, endsParagraph] = sentence;

  for (std::size_t word = 0; word < passage.words.size(); ++word) {
    out << textBefore(passage, word) << spellingOf(passage, word);
    if (!glosses[word].empty())
      out << " \"" << glosses[word] << '"';
    if (skips[word] == Skip::heading)
      out << " (heading)";
    if (skips[word] == Skip::ignored)
      out << " (ignored)";
  }

  out << textBefore(passage, passage.words.size()) << '\n';
  if (endsParagraph)
    out << '\n';
}

inline void printText(const Book& book, Session& session, const std::size_t first, std::ostream& out) {
  constexpr std::size_t kMostShown = 10;

  auto at = first == 0 ? sentenceAfter(book.text, 0) : std::optional{first};
  auto number = at ? sentencesUpTo(book.text, *at) : 0;

  for (std::size_t shown = 0; at && shown < kMostShown; ++shown) {
    out << '[' << number << "] ";
    printWritten(sentenceAt(book, session, *at), out);
    at = sentenceAfter(book.text, *at);
    ++number;
  }
}

inline void printManual(const std::string_view command, std::ostream& out) {
  const auto* const page = std::ranges::find(kManual, command, &ManualPage::name);
  printPages(page == std::end(kManual) ? std::span{kManual} : std::span{page, 1}, out);
}

inline void printShown(const Book& book, Session& session, const Outcome& outcome, std::ostream& out) {
  switch (outcome.shown) {
    case Shown::text:
      return printText(book, session, outcome.sentence, out);
    case Shown::manual:
      return printManual(outcome.helpWith, out);
    case Shown::names:
      return printPages(kNames, out);
    case Shown::history:
      return printHistory(session.history, out);
    case Shown::save:
      return printSave(session, out);
    case Shown::words:
      if (outcome.words.size() == 1)
        return printReadings(session, outcome.words[0], out);
      return printSentence(session, outcome.words, out);
  }
}

inline std::string_view howToWrite(const std::string_view line) {
  const auto* const page = std::ranges::find(kManual, line, &ManualPage::name);
  return page == std::end(kManual) ? std::string_view{} : page->use;
}

} // namespace Sager
