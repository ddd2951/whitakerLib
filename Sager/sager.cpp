#include "sager.hpp"

#include "command.hpp"
#include "link.hpp"
#include "print.hpp"

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "generated/run_generated.inc"

namespace Sager {

namespace {

void add(History& history, const std::string_view line) {
  history.lines.resize(history.now);
  history.lines.emplace_back(line);
  ++history.now;
}

Outcome runOne(const Passage& passage, World& world, Scratch& scratch, const std::string_view line,
               const std::size_t placeInHistory) {
  scratch.before = world;
  const auto outcome = changeWorld(passage, world, scratch, line);
  if (outcome.ran != Ran::ok)
    return outcome;

  if (const auto rest = after(line, "meaning"))
    if (const auto gloss = glossIn(passage, *rest); gloss && !gloss->text.empty())
      world.glosses[gloss->word] = std::uint32_t(placeInHistory);

  if (settle(passage, world, scratch))
    return outcome;
  world = scratch.before;
  return {.ran = Ran::doesNotFit};
}

Outcome runGroup(const Passage& passage, World& world, Scratch& scratch, const std::string_view lines,
                 const std::size_t placeInHistory) {
  scratch.beforeGroup = world;
  const auto refuse = [&](const Ran ran) {
    world = scratch.beforeGroup;
    return Outcome{.ran = ran};
  };

  std::size_t openGroups = 0;
  bool isEmpty = true;
  for (std::size_t at = 0; at < lines.size();) {
    const auto line = lineOf(lines, at);
    at += line.size() + 1;

    if (line == "done") {
      if (isEmpty)
        return refuse(Ran::emptyGroup);
      if (--openGroups > 0)
        continue;
      const bool isLastLine = at > lines.size();
      return isLastLine ? Outcome{} : refuse(Ran::notDone);
    }

    const bool isGroup = after(line, "group").has_value();
    if (openGroups == 0 && !isGroup)
      return refuse(Ran::noSuchOption);
    if (const auto outcome = runOne(passage, world, scratch, line, placeInHistory); outcome.ran != Ran::ok)
      return refuse(outcome.ran);

    if (isGroup)
      ++openGroups;
    isEmpty = isGroup;
  }
  return refuse(Ran::notDone);
}

Outcome runKept(const Passage& passage, World& world, Scratch& scratch, const std::string_view line,
                const std::size_t placeInHistory) {
  return line.contains('\n') ? runGroup(passage, world, scratch, line, placeInHistory)
                             : runOne(passage, world, scratch, line, placeInHistory);
}

void replay(Session& session) {
  auto& [passage, world, selected, history, open, hasBrokenWork, scratch] = session;
  resetWorld(world, passage);
  for (std::size_t each = 0; each < history.now; ++each)
    runKept(passage, world, scratch, history.lines[each], each);
}

Outcome runLine(const Book& book, Session& session, const std::string_view line) {
  auto& [passage, world, selected, history, open, hasBrokenWork, scratch] = session;
  const auto placeInHistory = history.now;

  const bool isKept = changesSentence(line);
  auto outcome = isKept ? runKept(passage, world, scratch, line, placeInHistory) : runCommand(book, session, line);
  if (outcome.ran != Ran::ok)
    return outcome;

  const bool isRead = after(line, "read").has_value();
  if (isRead) {
    selected = {};
    history = {};
  }

  if (isKept)
    add(history, line);
  else if (isRead || history.now != placeInHistory)
    replay(session);

  if (outcome.words.empty())
    outcome.words = selected;
  return outcome;
}

Asks asksOf(const std::string_view line) {
  if (after(line, "open") || line == "next" || line == "back")
    return Asks::toOpen;
  if (after(line, "select"))
    return Asks::toSelect;
  if (changesSentence(line) || after(line, "go") || line == "done")
    return Asks::toChange;
  return Asks::toLook;
}

Outcome openSentence(const Book& book, Session& session) {
  const std::string_view text = book.text;
  const auto outcome = runLine(book, session, lineOf(text, session.open.at));
  if (outcome.ran != Ran::ok)
    return outcome;

  session.hasBrokenWork = false;
  forEachLineOrGroup(workUnder(text, session.open.at), [&](const std::string_view line) {
    const bool isWork = asksOf(line) == Asks::toChange;
    if (!isWork || runLine(book, session, line).ran != Ran::ok)
      session.hasBrokenWork = true;
  });
  return outcome;
}

void putWork(Book& book, const Session& session) {
  const auto work = workUnder(book.text, session.open.at);

  // INFO: The last line of a file may have no end.
  const bool isLineEnded = book.text[startIn(book.text, work) - 1] == '\n';
  replaceIn(book, work, (isLineEnded ? "" : "\n") + workOf(session.history));
}

void putAbout(Book& book, SentenceAt& open, const std::string& name, const std::string& says) {
  const auto old = lineAbout(book.text, name);
  const auto oldSize = old.size();
  const auto line = aboutLine(name, says);

  replaceIn(book, old, line);
  open.at += line.size() - oldSize;
}

// NOTE: The readings in a book are numbers from this dictionary, so the line is never updated.
void putDictionary(Book& book, SentenceAt& open) {
  if (lineAbout(book.text, "dictionary").empty())
    putAbout(book, open, "dictionary", whitaker::kVersion);
}

Outcome runAndKeep(Book& book, Session& session, const std::string_view line) {
  if (!isClean(line))
    return {.ran = Ran::notPlainText};

  const auto open = session.open;
  const bool isInBook = open.at != 0 && !open.isOwn;
  const bool isWork = isInBook && asksOf(line) == Asks::toChange;
  if (isWork && session.hasBrokenWork)
    return {.ran = Ran::brokenWork};

  const auto outcome = runLine(book, session, line);
  if (outcome.ran != Ran::ok)
    return outcome;

  if (session.open != open) {
    auto opened = openSentence(book, session);
    // INFO: Past one that is too long.
    const bool isStep = line == "next" || line == "back";
    while (isStep && opened.ran != Ran::ok && runLine(book, session, line).ran == Ran::ok)
      opened = openSentence(book, session);
    if (opened.ran != Ran::ok)
      session.open = open;
    return opened;
  }

  if (after(line, "read"))
    session.open.isOwn = true;
  if (isWork) {
    putWork(book, session);
    putDictionary(book, session.open);
    putAbout(book, session.open, "at", std::to_string(session.open.number));
  }
  return outcome;
}

std::string whyRefused(const Book& book, const Session& session, const Outcome& outcome, const std::string_view line) {
  const std::string said{saidOf(outcome.ran)};
  if (outcome.ran != Ran::noSuchOption && outcome.ran != Ran::noWords)
    return said;

  if (const auto use = howToWrite(line); !use.empty())
    return said + ", write it as: " + std::string{use};
  if (outcome.ran == Ran::noWords)
    return said;

  if (outcome.asks == Asks::toOpen)
    return "there is no such sentence, the book has " + std::to_string(sentencesUpTo(book.text, book.text.size()));
  return saidOfWords(session.passage, nameAndRest(line).rest);
}

struct LeftByRole {
  LiveReadings live{};
  std::vector<bool> canBe{};
};

LeftByRole leftBy(const Passage& passage, const World& world, const Columns& role, const WithRole with) {
  LeftByRole out{.live = world.live};
  for (std::size_t each = 0; each < passage.words.size(); ++each) {
    const auto word = passage.words[each];
    const auto all = readingBits(passage, word);
    for (std::size_t reading = 0; reading < all.size(); ++reading)
      if (hasRole(role, all[reading], with) != (with == WithRole::keep))
        out.live.takeAway(word.readings, reading);

    out.canBe.push_back(!isSkipped(world, each) && out.live.countLeft(word.readings) != 0);
  }
  return out;
}

} // namespace

Outcome run(Book& book, Session& session, const std::string_view line) {
  auto outcome = runAndKeep(book, session, line);
  outcome.asks = asksOf(line);
  return outcome;
}

void openLast(const Book& book, Session& session) {
  const auto number = shelvedOf(book.text).at;
  const auto at = sentenceNumbered(book.text, number);
  if (!at)
    return;

  session.open = {.at = *at, .number = number};
  if (openSentence(book, session).ran != Ran::ok)
    session.open = {};
}

const World* preview(Session& session, const std::string_view line) {
  auto& tried = session.scratch.tried;
  tried = session.world;

  const auto outcome = runKept(session.passage, tried, session.scratch, line, session.history.now);
  return outcome.ran == Ran::ok ? &tried : nullptr;
}

std::string writtenSentence(const Session& session) {
  std::ostringstream out{};
  printSentence(session, session.selected, out);
  return std::move(out).str();
}

void printAnswer(const Book& book, Session& session, const Outcome& outcome, const std::string_view line,
                 const std::string_view sentenceBefore, std::ostream& out) {
  if (outcome.ran != Ran::ok) {
    out << whyRefused(book, session, outcome, line) << "\n\n";
    return;
  }

  if (outcome.asks == Asks::toOpen)
    out << "sentence " << session.open.number << " of " << sentencesUpTo(book.text, book.text.size()) << '\n';
  if (outcome.asks == Asks::toChange)
    printChanges(sentenceBefore, writtenSentence(session), out);
  else
    printShown(book, session, outcome, out);
  out << '\n';
}

std::string_view glossOf(const Session& session, const std::size_t word) {
  const auto written = session.world.glosses[word];
  if (!written)
    return {};

  std::string_view out{};
  forEachLine(session.history.lines[*written], [&](const std::string_view line) {
    const auto rest = after(line, "meaning");
    const auto gloss = rest ? glossIn(session.passage, *rest) : std::nullopt;
    if (gloss && gloss->word == word)
      out = gloss->text;
  });
  return out;
}

void eachFit(Session& session, const std::span<const Columns> roles, const WithRole with, const Requirement agreement,
             const std::function<bool(const Fit&)>& visit) {
  if (roles.empty() || roles.size() > 2)
    return;

  const auto& passage = session.passage;
  const auto& world = session.world;
  auto& scratch = session.scratch;
  auto& tried = scratch.tried;

  const auto taken = [&](const std::size_t each) {
    const auto wordReadings = passage.words[each].readings;
    return world.live.countLeft(wordReadings) - tried.live.countLeft(wordReadings);
  };

  std::bitset<kMostWords> isMatched{};
  for (const auto& match : std::span{world.matches}.first(world.matchCount))
    isMatched.set(match.first).set(match.second);
  if (isMatched.any())
    scratch.before = tried = world;

  const auto startWith = [&](const std::size_t a, const std::size_t b) {
    if (isMatched[a] || isMatched[b])
      tried.live = world.live;
  };
  // INFO: What a word loses, the words it is matched with can lose too, until one of them has nothing left.
  const auto matchesHold = [&](const std::size_t a, const std::size_t b) {
    return (!isMatched[a] && !isMatched[b]) || settle(passage, tried, scratch);
  };

  const auto asA = leftBy(passage, world, roles[0], with);
  if (roles.size() == 1) {
    for (std::size_t a = 0; a < passage.words.size(); ++a) {
      if (!asA.canBe[a])
        continue;
      startWith(a, a);
      tried.live.copyWord(asA.live, passage.words[a].readings);
      if (!matchesHold(a, a))
        continue;
      if (const auto count = taken(a); count != 0 && !visit({.words = {a, a}, .taken = count, .left = tried}))
        return;
    }
    return;
  }

  const auto asB = leftBy(passage, world, roles[1], with);
  gatherClauses(passage, world, scratch);
  for (std::size_t a = 0; a < passage.words.size(); ++a) {
    if (!asA.canBe[a])
      continue;
    for (std::size_t b = 0; b < passage.words.size(); ++b) {
      if (a == b || !asB.canBe[b])
        continue;
      startWith(a, b);
      tried.live.copyWord(asA.live, passage.words[a].readings);
      tried.live.copyWord(asB.live, passage.words[b].readings);
      if (!pairUp(passage, tried, scratch, agreement, a, b) || !matchesHold(a, b))
        continue;
      if (!visit({.words = {a, b}, .taken = taken(a) + taken(b), .left = tried}))
        return;
    }
  }
}

WrittenSentence sentenceAt(const Book& book, Session& session, const std::size_t at) {
  auto& [tried, before, beforeGroup, clauseOf, unopened, glosses] = session.scratch;
  const std::string_view text = book.text;

  findWords(unopened, lineOf(text, at).substr(kNextRead.size() - 1).substr(0, kMostText));
  const auto count = unopened.words.size();
  std::fill_n(glosses.begin(), count, std::string_view{});
  std::fill_n(tried.skips.begin(), count, Skip::none);

  const auto show = [&](const std::string_view line) {
    if (const auto rest = after(line, "meaning")) {
      if (const auto gloss = glossIn(unopened, *rest))
        glosses[gloss->word] = gloss->text;
      return;
    }
    const auto ignored = after(line, "ignore");
    const auto skipped = ignored ? ignored : after(line, "heading");
    if (const auto words = skipped ? namedWordsIn(unopened, *skipped) : std::nullopt)
      skipWords(unopened, tried, *words, ignored ? Skip::ignored : Skip::heading);
  };

  const auto work = workUnder(text, at);
  forEachLineDone(work, show);

  const auto end = startIn(text, work) + work.size();
  const bool isEmptyLineNext = end < text.size() && text[end] == '\n';
  return {.passage = unopened,
          .glosses = std::span{glosses}.first(count),
          .skips = std::span{tried.skips}.first(count),
          .endsParagraph = isEmptyLineNext};
}

std::span<const ManualPage> manual() { return kManual; }

void printPages(const std::span<const ManualPage> pages, std::ostream& out) {
  for (const auto& page : pages)
    out << page.use << "\n    " << page.says << '\n';
}

} // namespace Sager
