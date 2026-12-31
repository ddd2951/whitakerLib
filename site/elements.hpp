#pragma once

#include "annotations_page.hpp"
#include "annotations_tab.hpp"
#include "boxes.hpp"
#include "buttons_and_menus.hpp"
#include "card_window.hpp"
#include "own_cards.hpp"
#include "shelf_of_books.hpp"
#include "solve.hpp"
#include "terminal.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Site {

inline std::uint32_t choiceRow(Page& page, const std::uint32_t parent, const Screen& screen, const Side side,
                               const std::size_t at) {
  const auto place = screen.solving.pickedPlace;
  const auto& found = screen.solving.choices[place.word];
  const auto live = liveOf(screen, screen.session.world, place.word);

  if (!isRowLeft(found, live, side, at))
    return box(page, parent, stylesOf(Style::siteRow, Style::siteCrossed));

  const Event choose{.press = Press::chooseRow, .place = place, .side = side, .row = std::uint32_t(at)};
  const bool isOnlyOneLeft = rowsLeft(found, live, side) == 1;
  const bool isChosen = isOnlyOneLeft && rowsOn(found, side) != 1;
  const auto node = box(page, parent, isChosen ? stylesOf(Style::siteRow, Style::chosen) : stylesOf(Style::siteRow),
                        putEvent(page, choose));
  if (!isOnlyOneLeft)
    button(page, node, buttons::crossRow(place, side, at));
  return node;
}

inline void sensesToWrite(Page& page, const std::uint32_t parent, const Place place, const Entry& entry,
                          const std::size_t row) {
  for (const auto sense : senses(entry.meaning)) {
    if (isExplanation(sense)) {
      span(page, parent, sense, stylesOf(Style::dim));
      continue;
    }

    const auto text = putText(page, std::string{sense});
    const Event write{.press = Press::writeGloss, .place = place, .text = text, .row = std::uint32_t(row)};
    add(page, parent, {.kind = Kind::button, .text = text, .event = putEvent(page, write)});
  }
}

inline std::vector<std::uint32_t> meaningRows(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto place = screen.solving.pickedPlace;
  const auto list = box(page, parent, {});
  textLine(page, list, "Meanings", stylesOf(Style::head));

  std::vector<std::uint32_t> rows{};
  for (const auto& entry : screen.solving.choices[place.word].entries) {
    const auto at = rows.size();
    const auto row = choiceRow(page, list, screen, Side::entry, at);
    textLine(page, row, entry.title, stylesOf(Style::wlibPart));
    sensesToWrite(page, box(page, row, stylesOf(Style::wlibMeaning)), place, entry, at);
    rows.push_back(row);
  }
  return rows;
}

inline std::vector<std::uint32_t> readingRows(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto list = box(page, parent, {});
  textLine(page, list, "Readings", stylesOf(Style::head));

  std::vector<std::uint32_t> rows{};
  for (const auto& form : screen.solving.choices[screen.solving.pickedPlace.word].forms) {
    const auto row = choiceRow(page, list, screen, Side::form, rows.size());
    textLine(page, row, form.first, stylesOf(Style::wlibGrammar));
    if (!form.rest.empty())
      textLine(page, row, form.rest, stylesOf(Style::dim));
    rows.push_back(row);
  }
  return rows;
}

inline void choices(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto word = screen.solving.pickedPlace.word;
  const auto& found = screen.solving.choices[word];
  if (found.pairs.empty()) {
    textLine(page, parent, "Not in the dictionary. Write your own meaning above.", stylesOf(Style::dim));
    return;
  }

  const auto within = box(page, parent, stylesOf(Style::siteLinks));
  const auto meanings = meaningRows(page, within, screen);
  const auto readings = readingRows(page, within, screen);

  const auto isPairLeft = pairsLeft(found, liveOf(screen, screen.session.world, word));
  for (std::size_t pair = 0; pair < found.pairs.size(); ++pair)
    page.lines.push_back({.from = meanings[found.pairs[pair].entry],
                          .to = readings[found.pairs[pair].form],
                          .within = within,
                          .look = isPairLeft[pair] ? LineLook::plain : LineLook::faded});
}

struct WordLook {
  StyleBits styles{};
  std::string_view gloss{};
  bool isGlossBeingWritten{};
  std::string count{};
  bool isCountPreviewed{};
};

inline std::uint32_t word(Page& page, const std::uint32_t parent, const std::string_view spelling, const Event event,
                          const WordLook& look) {
  const auto column = add(page, parent, {.kind = Kind::span, .styles = stylesOf(Style::siteColumn)});
  const auto node = add(page, column,
                        {.kind = Kind::span,
                         .text = putText(page, std::string{spelling}),
                         .event = putEvent(page, event),
                         .styles = look.styles});

  if (look.isGlossBeingWritten)
    add(page, column,
        {.kind = Kind::input,
         .text = putText(page, std::string{look.gloss}),
         .event = putEvent(page, {.press = Press::writeGloss}),
         .styles = stylesOf(Style::siteGloss)});
  else if (!look.gloss.empty())
    span(page, column, look.gloss, stylesOf(Style::siteGloss));

  if (!look.count.empty())
    span(page, column, look.count,
         look.isCountPreviewed ? stylesOf(Style::wlibCount, Style::siteFewer) : stylesOf(Style::wlibCount));
  return node;
}

inline Event playEvent(const Screen& screen, const std::size_t answer) {
  return {.press = Press::play,
          .tap = Tap::look,
          .place = {.sentence = screen.solving.pickedPlace.sentence, .word = screen.held.answers[answer].words[0]},
          .row = std::uint32_t(answer)};
}

inline void askRow(Page& page, const std::uint32_t parent, const std::string_view name, const std::string_view meaning,
                   const std::string_view end, const Event event, const StyleBits styles) {
  const auto at = add(page, parent, {.kind = Kind::button, .event = putEvent(page, event), .styles = styles});
  span(page, at, name, stylesOf(Style::name));
  span(page, at, meaning, stylesOf(Style::gist));
  span(page, at, end, stylesOf(Style::dim));
}

inline std::string saidOfPlaying(const CardRule& rule, const std::size_t removed) {
  if (removed == 0 && rule.tie != Arch::none)
    return "Only draws the arch";
  return "Removes " + std::to_string(removed) + (removed == 1 ? " reading" : " readings");
}

inline void answerRows(Page& page, const std::uint32_t parent, const Screen& screen, const TextSentence& sentence) {
  const auto& held = screen.held;
  const auto nameOfAnswer = [&](const Answer& answer) -> std::string_view {
    if (!isChoice(held.card.rule))
      return sentence.words[answer.words[0]].spelling;
    return answer.effect == Effect::keep ? "it is" : "it is not";
  };

  const auto rowStyles = held.headings.empty() ? stylesOf(Style::siteAsk) : stylesOf(Style::siteAsk, Style::sub);
  for (const auto& [at, meaning, removed] : held.rows) {
    const auto& answer = held.answers[at];
    const auto styles = held.previewedAnswer == at ? rowStyles | stylesOf(Style::chosen) : rowStyles;
    askRow(page, parent, nameOfAnswer(answer), meaning, saidOfPlaying(held.card.rule, removed), playEvent(screen, at),
           styles);
  }
}

// INFO: The meanings are there as the reader knows the sense, and the rules do not.
inline void asks(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto place = screen.solving.pickedPlace;
  const auto& sentence = *sentenceIfShown(screen, place.sentence);
  const auto& held = screen.held;
  const auto node = box(page, parent, stylesOf(Style::siteCard, Style::chosen));
  textLine(page, node, held.card.name, stylesOf(Style::head));

  if (held.headings.empty())
    answerRows(page, node, screen, sentence);
  for (const auto& [word, meaning] : held.headings) {
    const bool isUnfolded = unfoldedWord(held) == word;
    askRow(page, node, sentence.words[word].spelling, meaning, isUnfolded ? "\u25be" : "\u25b8",
           {.press = Press::askWord, .place = {.sentence = place.sentence, .word = word}},
           isUnfolded ? stylesOf(Style::siteAsk, Style::chosen) : stylesOf(Style::siteAsk));
    if (isUnfolded)
      answerRows(page, node, screen, sentence);
  }
  button(page, node, buttons::kPutBack);
}

inline std::optional<Event> answerAt(const Screen& screen, const Place place) {
  const auto& held = screen.held;
  const bool isAskingForHeading = isChoice(held.card.rule) || (!held.headings.empty() && !unfoldedWord(held));
  if (isAskingForHeading) {
    const bool isHeading = std::ranges::contains(held.headings, place.word, &Heading::word);
    return isHeading ? std::optional{Event{.press = Press::askWord, .place = place}} : std::nullopt;
  }

  const auto firstWordOf = [&](const AnswerRow& row) { return held.answers[row.answer].words[0]; };
  const auto row = std::ranges::find(held.rows, place.word, firstWordOf);
  return row != held.rows.end() ? std::optional{playEvent(screen, row->answer)} : std::nullopt;
}

inline bool isOpenAt(const Screen& screen, const std::uint32_t sentence) {
  return screen.solving.isOpenOnPage && screen.solving.pickedPlace.sentence == sentence;
}

inline bool canBeSolvedAt(const Screen& screen, const std::uint32_t sentence) {
  return isOpenAt(screen, sentence) && screen.solving.openInSager == sentence;
}

inline std::string readingsLeft(const Screen& screen) {
  std::size_t left = 0;
  for (std::size_t at = 0; at < screen.solving.choices.size(); ++at)
    left += leftIn(screen.solving.choices[at], liveOf(screen, screen.session.world, at));
  return std::to_string(left) + (left == 1 ? " reading left" : " readings left");
}

inline void addCount(WordLook& look, const Screen& screen, const std::size_t word) {
  const auto& choices = screen.solving.choices[word];
  const auto left = leftIn(choices, liveOf(screen, screen.session.world, word));
  if (!choices.pairs.empty() && left != 1)
    look.count = std::to_string(left);

  const auto& held = screen.held;
  look.isCountPreviewed = held.previewedAnswer && held.leftInPreview[word] != left;
  if (look.isCountPreviewed)
    look.count += " \u2192 " + std::to_string(held.leftInPreview[word]);
}

inline WordLook lookOf(const TextWord& word) {
  return {.styles = word.isKnown ? stylesOf(Style::w) : stylesOf(Style::w, Style::unknown), .gloss = word.gloss};
}

inline WordLook lookInOpenSentence(const Screen& screen, const TextWord& word, const Place place, const bool isAnswer) {
  auto look = lookOf(word);
  const auto& solving = screen.solving;
  const bool isPicked = place == solving.pickedPlace;
  look.isGlossBeingWritten = isPicked && !screen.session.hasBrokenWork;
  if (isPicked && solving.glossDraft)
    look.gloss = *solving.glossDraft;

  const auto at = place.word;
  const bool canBeSolved = canBeSolvedAt(screen, place.sentence);
  if (canBeSolved)
    addCount(look, screen, at);

  const auto& held = screen.held;
  const bool isHeld = !held.answers.empty();
  const bool isInPreview =
      canBeSolved && held.previewedAnswer && std::ranges::contains(held.answers[*held.previewedAnswer].words, at);
  const bool isOn = isInPreview || (isHeld ? unfoldedWord(held) == at : isPicked);
  const bool fitsCardInWindow =
      canBeSolved && !isHeld && screen.making && at < screen.making->fitsWord.size() && screen.making->fitsWord[at];
  if (isOn)
    look.styles = stylesOf(Style::w, Style::on);
  else if (isAnswer || fitsCardInWindow)
    look.styles = stylesOf(Style::w, Style::siteLand);
  return look;
}

inline void plain(Page& page, const std::uint32_t parent, const std::string_view text) {
  if (!text.empty())
    span(page, parent, text);
}

inline std::vector<std::uint32_t> wordsIn(Page& page, const std::uint32_t parent, const Screen& screen,
                                          const TextSentence& text, const std::uint32_t sentence) {
  const bool isAsking = canBeSolvedAt(screen, sentence) && !screen.held.answers.empty();

  std::vector<std::uint32_t> nodes{};
  for (std::uint32_t at = 0; at < text.words.size(); ++at) {
    const auto& textWord = text.words[at];
    const Place place{.sentence = sentence, .word = at};
    const Event pick{.press = Press::pickWord, .place = place};
    const auto answer = isAsking ? answerAt(screen, place) : std::nullopt;

    plain(page, parent, text.between[at]);
    nodes.push_back(word(page, parent, textWord.spelling, answer.value_or(pick),
                         lookInOpenSentence(screen, textWord, place, answer.has_value())));
  }
  return nodes;
}

inline void arches(Page& page, const std::uint32_t within, const Screen& screen,
                   const std::span<const std::uint32_t> nodes) {
  const auto arch = [&](const std::uint32_t first, const std::uint32_t second, const LineLook look) {
    if (first != second && first < nodes.size() && second < nodes.size())
      page.lines.push_back({.from = nodes[first], .to = nodes[second], .within = within, .look = look});
  };

  for (const auto& [first, second, isUnder] : Sager::visibleArcs(screen.session.world))
    arch(first, second, isUnder ? LineLook::under : LineLook::arc);

  if (screen.held.previewedAnswer) {
    const auto [first, second] = screen.held.answers[*screen.held.previewedAnswer].words;
    arch(first, second, screen.held.card.rule.tie == Arch::under ? LineLook::underPreview : LineLook::preview);
  }
}

inline void progressRow(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto row = box(page, parent, stylesOf(Style::siteButtons));
  textLine(page, row, readingsLeft(screen), stylesOf(Style::dim));

  const auto now = screen.session.history.now;
  if (now != 0)
    button(page, row, buttons::undo(now));
}

inline void openSentenceBox(Page& page, const std::uint32_t parent, const Screen& screen, const TextSentence& text,
                            const std::string_view after) {
  const auto sentence = screen.solving.pickedPlace.sentence;
  const bool canBeSolved = canBeSolvedAt(screen, sentence);
  const bool isHeld = !screen.held.answers.empty();
  const auto at =
      box(page, parent, isHeld ? stylesOf(Style::siteSentence, Style::siteHeld) : stylesOf(Style::siteSentence),
          putEvent(page, {.press = Press::stay, .place = {.sentence = sentence}}));

  const auto words = box(page, at, stylesOf(Style::siteWords));
  button(page, words, buttons::kMinimiseSentence);
  const auto nodes = wordsIn(page, words, screen, text, sentence);
  plain(page, words, after);
  if (canBeSolved) {
    progressRow(page, words, screen);
    arches(page, words, screen, nodes);
  }

  if (screen.session.hasBrokenWork)
    textLine(page, at, Sager::saidOf(Sager::Ran::brokenWork), stylesOf(Style::dim));
  else if (!screen.solving.refusal.empty())
    textLine(page, at, screen.solving.refusal, stylesOf(Style::dim));
  if (!canBeSolved)
    return;
  if (isHeld)
    asks(page, at, screen);
  else
    choices(page, at, screen);
}

inline void closedText(Page& page, const std::uint32_t parent, const std::span<const TextSentence> sentences,
                       const std::uint32_t begin, const std::uint32_t end) {
  std::string piece{};
  Place pieceStart{};
  const auto endPiece = [&] {
    if (!piece.empty())
      add(page, parent,
          {.kind = Kind::span,
           .text = putText(page, std::exchange(piece, {})),
           .event = putEvent(page, {.press = Press::pickWord, .place = pieceStart}),
           .styles = stylesOf(Style::siteText)});
  };
  const auto putBetween = [&](const std::string_view text) {
    if (piece.empty())
      plain(page, parent, text);
    else
      piece += text;
  };

  for (auto sentence = begin; sentence < end; ++sentence) {
    const auto& text = sentences[sentence];
    for (std::uint32_t at = 0; at < text.words.size(); ++at) {
      const auto& word = text.words[at];
      const Place place{.sentence = sentence, .word = at};
      putBetween(text.between[at]);

      if (isPlain(word)) {
        if (piece.empty())
          pieceStart = place;
        piece += word.spelling;
      } else {
        endPiece();
        Site::word(page, parent, word.spelling, {.press = Press::pickWord, .place = place}, lookOf(word));
      }
    }
    putBetween(text.between.back());
  }
  endPiece();
}

inline void openText(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto& text = screen.sentences[screen.solving.pickedPlace.sentence];
  const std::string_view after{text.between.back()};
  const auto spaceAt = after.find_last_not_of(" \n") + 1;
  openSentenceBox(page, parent, screen, text, after.substr(0, spaceAt));
  plain(page, parent, after.substr(spaceAt));
}

inline std::uint32_t endOfParagraph(const std::span<const TextSentence> sentences, std::uint32_t sentence) {
  while (sentence < sentences.size())
    if (sentences[sentence++].between.back().ends_with("\n\n"))
      break;
  return sentence;
}

inline void passage(Page& page, const std::uint32_t parent, Screen& screen) {
  const auto all = box(page, parent, stylesOf(Style::sitePassage));
  const std::span<const TextSentence> sentences{screen.sentences};
  const auto open = screen.solving.pickedPlace.sentence;

  for (std::uint32_t begin = 0; begin < sentences.size();) {
    const auto end = endOfParagraph(sentences, begin);
    const bool hasOpen = screen.solving.isOpenOnPage && begin <= open && open < end;

    if (hasOpen) {
      const auto paragraph = box(page, all, stylesOf(Style::siteParagraph));
      closedText(page, paragraph, sentences, begin, open);
      openText(page, paragraph, screen);
      closedText(page, paragraph, sentences, open + 1, end);
    } else {
      const auto [kept, isNew] = screen.closedParagraphs.try_emplace(begin);
      if (isNew)
        closedText(kept->second, box(kept->second, kNone, stylesOf(Style::siteParagraph)), sentences, begin, end);
      addCopy(page, all, kept->second);
    }
    begin = end;
  }
}

inline void top(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto at = box(page, parent, stylesOf(Style::siteTop));
  textLine(page, at, titleOf(bookOf(screen).text), stylesOf(Style::siteTitle));
  draw(page, at, screen.singleWord, screen.books, {.book = screen.openedBook, .place = openOnPage(screen)});
  textLine(page, at, std::to_string(screen.percentRead) + "% of the book", stylesOf(Style::dim));
  if (!screen.areBooksKept)
    textLine(page, at, "Could not save. Download your books to keep them.", stylesOf(Style::dim));

  const auto row = box(page, at, stylesOf(Style::siteButtons));
  for (const auto each : {Menu::addText, Menu::library, Menu::decks})
    menu(page, row, screen, each, nameOf(each));
}

inline void leftStrip(Page& page, const std::uint32_t parent, const Screen& screen) {
  const bool isWide = screen.areMenusWide;
  const auto at = box(page, parent, isWide ? stylesOf(Style::siteStrip, Style::siteWide) : stylesOf(Style::siteStrip));
  button(page, at, buttons::widenMenus(isWide));
  button(
      page, at,
      buttons::openMenu(Menu::annotations, isWide ? nameOf(Menu::annotations) : "A", screen.menu == Menu::annotations));
  menu(page, at, screen, Menu::help, isWide ? nameOf(Menu::help) : "?");
  button(page, at, buttons::switchDay(screen.isDay, isWide));
}

inline std::string_view whatIn(const std::string_view line) {
  const auto first = Sager::lineOf(line, 0);
  return Sager::after(first, "group").value_or(first);
}

inline void stepsInGroup(Page& page, const std::uint32_t parent, const std::string_view group, const StyleBits styles) {
  const auto afterName = group.substr(group.find('\n') + 1);
  const auto steps = afterName.substr(0, afterName.rfind('\n'));

  std::size_t depth = 1;
  Sager::forEachLine(steps, [&](const std::string_view step) {
    if (step == "done") {
      --depth;
      return;
    }

    std::string indent{};
    for (std::size_t each = 0; each < depth; ++each)
      indent += "\u2003";
    textLine(page, parent, indent + std::string{whatIn(step)}, styles);
    if (Sager::after(step, "group"))
      ++depth;
  });
}

inline void history(Page& page, const std::uint32_t parent, const Screen& screen) {
  if (!canBeSolvedAt(screen, screen.solving.pickedPlace.sentence)) {
    textLine(page, parent, "Open a sentence to see its history", stylesOf(Style::dim));
    return;
  }

  const auto& [lines, now] = screen.session.history;
  const auto at = box(page, parent, stylesOf(Style::siteHistory));
  const auto opened = box(page, at, stylesOf(Style::sitePart));
  button(page, opened, buttons::goTo(0, "read " + std::string{Sager::textOf(screen.session.passage)}, now == 0));

  for (std::size_t each = 0; each < lines.size(); ++each) {
    const std::string_view step = lines[each];
    const bool isGroup = step.contains('\n');
    const bool isGroupNotDone = !isGroup && Sager::after(step, "group");
    const bool isUnfolded = isGroup && screen.solving.unfoldedGroup == each;
    const auto undone = each >= now ? stylesOf(Style::dim) : StyleBits{};

    const auto row = box(page, at, stylesOf(Style::sitePart) | undone);
    const auto name = std::string{whatIn(step)} + (isGroupNotDone ? " \u2026" : "");
    button(page, row, buttons::goTo(each + 1, name, each + 1 == now));
    if (isGroup)
      button(page, row, buttons::openGroup(each, isUnfolded));
    if (isUnfolded)
      stepsInGroup(page, at, step, undone);
  }
}

inline void hand(Page& page, const std::uint32_t parent, const Screen& screen) {
  if (!canBeSolvedAt(screen, screen.solving.pickedPlace.sentence)) {
    textLine(page, parent, "Open a sentence to draw cards.", stylesOf(Style::dim));
    return;
  }
  const auto& cards = screen.solving.hand;
  if (cards.empty()) {
    textLine(page, parent, "None of your current cards fit this sentence.", stylesOf(Style::dim));
    return;
  }

  const auto row = box(page, parent, stylesOf(Style::rows));
  for (std::uint32_t at = 0; at < cards.size(); ++at) {
    const auto& card = cards[at];
    const bool isHeld = screen.held.card.name == card.name;
    const auto node = add(page, row,
                          {.kind = Kind::button,
                           .event = putEvent(page, {.press = Press::holdCard, .row = at}),
                           .styles = isHeld ? stylesOf(Style::siteDrag, Style::on) : stylesOf(Style::siteDrag)});
    span(page, node, card.name, stylesOf(Style::name));
    span(page, node, card.about);
  }
}

inline bool hasPlayedCard(const Screen& screen) {
  const auto& [lines, now] = screen.session.history;
  const auto isGroup = [](const std::string_view line) { return Sager::after(line, "group").has_value(); };
  return std::ranges::any_of(lines | std::views::take(now), isGroup);
}

inline void howToPlay(Page& page, const std::uint32_t parent, const Screen& screen) {
  const bool canPlay = canBeSolvedAt(screen, screen.solving.pickedPlace.sentence) && !screen.solving.hand.empty();
  if (canPlay && !hasPlayedCard(screen))
    textLine(page, parent, "Stuck? Try a card. It helps, but the answer is yours.", stylesOf(Style::dim));
}

inline void terminalView(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto at = box(page, parent, stylesOf(Style::siteTerminal));
  if (screen.terminal.entries.empty())
    textLine(page, at, "help shows what you can write here", stylesOf(Style::dim));
  for (const auto& [isCommand, text] : screen.terminal.entries)
    textLine(page, at, isCommand ? "> " + text : text, isCommand ? StyleBits{} : stylesOf(Style::dim));

  const auto prompt = box(page, at, {});
  span(page, prompt, ">");
  add(page, prompt,
      {.kind = Kind::textarea,
       .text = putText(page, screen.terminal.typed),
       .event = putEvent(page, {.press = Press::writeLines})});
}

inline void panel(Page& page, const std::uint32_t parent, const Screen& screen) {
  const auto at = box(page, parent, stylesOf(Style::sitePanel));
  const auto tabs = box(page, at, stylesOf(Style::siteTabs));
  for (const auto tab : {Tab::cards, Tab::history, Tab::terminal, Tab::annotations})
    button(page, tabs, buttons::openTab(tab, screen.isPanelOpen && screen.tab == tab));

  if (!screen.isPanelOpen) {
    howToPlay(page, tabs, screen);
    if (screen.solving.isOpenOnPage)
      hand(page, box(page, at, stylesOf(Style::sitePeek)), screen);
    else
      textLine(page, tabs, "Click a word to see its meanings.", stylesOf(Style::dim));
    return;
  }

  button(page, tabs, buttons::kMinimisePanel);
  const auto open = box(page, at, {});
  switch (screen.tab) {
    case Tab::cards:
      howToPlay(page, open, screen);
      hand(page, open, screen);
      return;

    case Tab::history:
      return history(page, open, screen);
    case Tab::terminal:
      return terminalView(page, open, screen);
    case Tab::annotations:
      return annotationsTab(page, open, screen);
  }
}

inline Page draw(Screen& screen) {
  Page page{};
  const auto all = box(page, kNone, stylesOf(Style::siteScreen));
  top(page, all, screen);

  const auto main = box(page, all, stylesOf(Style::siteMain));
  leftStrip(page, main, screen);
  passage(page, main, screen);

  panel(page, all, screen);
  if (screen.making)
    cardWindow(page, all, screen);
  if (screen.menu == Menu::annotations)
    annotationsPage(page, all, screen);
  return page;
}

} // namespace Site
