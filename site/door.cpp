// INFO: The door between C++ and the browser. JavaScript asks for the page with draw, and sends back the number of what
//  was pressed, pointed at or written in. A bool says if there is something new to draw. Every draw has to reach the
//  screen, as the next one is compared with it.
//
//  The browser keeps the books and decks. It brings them all before start, and toKeep gives it those that changed.
//  A book has a number from 0 up, and a deck from -1 down.
#include "delta.hpp"
#include "elements.hpp"
#include "press.hpp"

#include <sager.hpp>

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using emscripten::val;
using Site::Press;

Site::Screen screen{};
Site::Page page{};
std::vector<Site::Change> changes{};

template <std::size_t Size> val names(const std::string_view (&from)[Size]) {
  auto out = val::array();
  for (const auto name : from)
    out.call<void>("push", std::string{name});
  return out;
}

val kinds() { return names(Site::kKindTags); }

val styles() { return names(Site::kStyleNames); }

template <typename Row> constexpr std::size_t kNumbersIn = sizeof(Row) / sizeof(std::uint32_t);

// NOTE: site.js counts on these, and on the order of the fields.
static_assert(kNumbersIn<Site::Node> == 6 && offsetof(Site::Node, styles) == 4 * sizeof(std::uint32_t));
static_assert(kNumbersIn<Site::Change> == 2);
static_assert(kNumbersIn<Site::Line> == 4);
static_assert(kNumbersIn<Site::Bar> == 4);

// NOTE: Not a copy but a view of the module's memory. It is lost when that grows, so nothing may be made after it.
template <typename Row> val numbersOf(const std::vector<Row>& rows) {
  return val(emscripten::typed_memory_view(rows.size() * kNumbersIn<Row>,
                                           reinterpret_cast<const std::uint32_t*>(rows.data())));
}

val numbers(const std::initializer_list<std::uint32_t> all) {
  auto out = val::array();
  for (const auto each : all)
    out.call<void>("push", each);
  return out;
}

val textsToWrite() {
  auto out = val::array();
  for (std::size_t at = 0; at < changes.size(); ++at) {
    const bool isWritten = (changes[at].differs & std::to_underlying(Site::Differs::text)) != 0;
    if (const auto text = Site::textAt(page, page.nodes[at]); isWritten && text)
      out.call<void>("push", std::string{*text});
  }
  return out;
}

val draw() {
  if (screen.books.empty())
    Site::addFirstBook(screen);

  Site::storeBooks(screen);
  auto next = Site::draw(screen);
  changes = Site::changesOf(page, next);
  page = std::move(next);

  auto out = val::object();
  out.set("isDay", screen.isDay);
  out.set("texts", textsToWrite());
  out.set("scroll", std::to_underlying(std::exchange(screen.scroll, Site::Scroll::stay)));
  out.set("readFrom", numbers({screen.readFrom.sentence, screen.readFrom.word}));
  out.set("pixelsAboveTop", Site::placeInBook(screen.places, screen.openedBook).pixelsAboveTop);
  out.set("nodes", numbersOf(page.nodes));
  out.set("changes", numbersOf(changes));
  out.set("lines", numbersOf(page.lines));
  out.set("bars", numbersOf(page.bars));
  return out;
}

const Site::Event* eventAt(const unsigned at) { return at < page.events.size() ? &page.events[at] : nullptr; }

bool press(const unsigned at, const bool byFinger) {
  const auto* const event = eventAt(at);
  if (event == nullptr || event->press == Press::stay)
    return false;

  Site::press(screen, page, *event, byFinger);
  return true;
}

bool look(const unsigned at) {
  const auto* const event = eventAt(at);
  const bool isAnswer = event != nullptr && event->press == Press::play;
  return Site::previewAnswer(screen, isAnswer ? std::optional<std::size_t>{event->row} : std::nullopt);
}

void lift(const unsigned at) {
  if (const auto* const event = eventAt(at))
    Site::lift(screen, *event);
}

bool letGo(const bool isOutsideWindow) { return Site::letGo(screen, isOutsideWindow); }

void type(const unsigned at, const std::string& text) {
  const auto* const event = eventAt(at);
  if (event == nullptr)
    return;

  if (event->press == Press::writeGloss)
    screen.solving.glossDraft = text;
  if (event->press == Press::writeLines)
    screen.terminal.typed = text;
  if (event->press == Press::writePasted)
    screen.pasted = text;
  if (event->press == Press::findSingleWord)
    screen.singleWord.typed = text;
  if (event->press == Press::nameCard && screen.making)
    screen.making->card.name = text;

  // INFO: It is on the screen already, so the Page has to have it too.
  for (const auto& node : page.nodes)
    if (node.event == at && node.text != Site::kNone)
      page.texts[node.text] = text;
}

std::optional<Site::Place> placeAt(const unsigned at, const unsigned byte) {
  const auto* const event = eventAt(at);
  return event != nullptr ? Site::placeIn(screen, event->place, byte) : std::nullopt;
}

bool pressText(const unsigned at, const unsigned byte) {
  const auto place = placeAt(at, byte);
  if (place)
    Site::press(screen, page, {.press = Press::pickWord, .place = *place}, false);
  return place.has_value();
}

// INFO: The Node a word is in, and how many bytes into its text the word starts.
val spotOf(const unsigned sentence, const unsigned word) {
  const Site::Place place{.sentence = sentence, .word = word};
  auto found = Site::kNone;
  for (std::uint32_t at = 0; at < page.nodes.size(); ++at) {
    const auto* const event = eventAt(page.nodes[at].event);
    const bool isInText = event != nullptr && (event->press == Press::pickWord || event->press == Press::stay);
    if (isInText && event->place <= place)
      found = at;
  }
  if (found == Site::kNone)
    return val::undefined();

  const bool isPiece = page.nodes[found].styles == Site::stylesOf(Site::Style::siteText);
  const auto first = page.events[page.nodes[found].event].place;
  return numbers({found, isPiece ? std::uint32_t(Site::bytesTo(screen, first, place)) : 0});
}

bool readTo(const unsigned lastInSight, const unsigned byte) {
  const auto place = placeAt(lastInSight, byte);
  return place && Site::readTo(screen, place->sentence);
}

void take(const unsigned at, const std::string& fileName, const std::string& bytes) {
  constexpr std::size_t kLargestFile = 32u << 20;
  const auto* const event = eventAt(at);
  if (event == nullptr || event->press != Press::pickFile)
    return;
  if (!Site::keepDraft(screen))
    return;

  if (bytes.size() > kLargestFile)
    return Site::refuseFile(screen, fileName, bytes.size(), "it is too large");
  if (const auto why = Sager::whyUnclean(bytes); !why.empty())
    return Site::refuseFile(screen, fileName, bytes.size(), why);

  if (screen.menu == Site::Menu::annotations)
    return Site::addTreebank(screen, fileName, Sager::plainTextOf(bytes));

  const auto title = fileName.substr(0, fileName.rfind('.'));
  Site::addTextOrDeck(screen, Sager::plainTextOf(bytes), {.name = title, .format = "txt"});
}

bool pressKey(const std::string& key) { return !Site::keepDraft(screen) || Site::pressKey(screen, key); }

int bring(const std::string& text) {
  if (Site::isDeck(text)) {
    screen.decks.push_back(Site::deckIn(text).deck);
    return -int(screen.decks.size());
  }
  Site::addClosedBook(screen, text, false);
  const auto at = std::uint32_t(screen.books.size() - 1);
  screen.storage.keepBook(at, text);
  return int(at);
}

void start(const unsigned last, const unsigned top, const unsigned topWord, const unsigned open, const unsigned word) {
  if (last < screen.books.size() && Site::openBook(screen, last))
    Site::goOnReading(screen, {.sentence = top, .word = topWord}, {.sentence = open, .word = word});
  if (const auto* const picked = Site::pickedWord(screen))
    Site::feed(screen.singleWord, screen.books, picked->spelling);

  // INFO: That one may be broken or gone.
  for (std::uint32_t at = 0; !Site::isBookOpen(screen) && at < screen.books.size(); ++at)
    Site::openBook(screen, at);
  if (!Site::isBookOpen(screen))
    Site::addFirstBook(screen);
}

val readingAt(const unsigned topInSight, const unsigned byte) {
  const auto open = Site::openOnPage(screen);
  const auto top = placeAt(topInSight, byte).value_or(Site::Place{.sentence = Site::kNone});
  return numbers({screen.openedBook, top.sentence, top.word, open.sentence, open.word});
}

void leaveAt(const unsigned top, const unsigned topWord, const float pixelsAboveTop) {
  Site::leaveAt(
      screen.places, screen.openedBook,
      {.top = {.sentence = top, .word = topWord}, .pixelsAboveTop = pixelsAboveTop, .open = Site::openOnPage(screen)});
}

val toKeep() {
  Site::storeBooks(screen);
  auto out = val::array();
  const auto put = [&](const int at, std::string text) {
    auto one = val::object();
    one.set("at", at);
    one.set("text", std::move(text));
    out.call<void>("push", one);
  };

  for (std::uint32_t at = 0; at < screen.books.size(); ++at)
    if (std::exchange(screen.books[at].isChanged, false))
      put(int(at), screen.books[at].text);
  for (std::size_t at = 0; at < screen.decks.size(); ++at)
    if (std::exchange(screen.decks[at].isChanged, false))
      put(-int(at) - 1, Site::textOf(screen.decks[at]));
  return out;
}

unsigned openedBook() { return screen.openedBook; }

bool bringTreebanks(const unsigned book, const val& files) {
  if (book != screen.openedBook || !Site::isBookOpen(screen))
    return false;
  // NOTE: The reader can add a file before the kept ones are here. Then the list has to be kept again, with all of them.
  const bool isAddedBefore = !screen.treebanks.empty();
  for (const auto& each : emscripten::vecFromJSArray<val>(files)) {
    const auto name = each["name"].as<std::string>();
    if (!std::ranges::contains(screen.treebanks, name, &Site::LoadedTreebank::name))
      Site::addTreebank(screen, name, each["file"].as<std::string>());
  }
  screen.areTreebanksChanged = isAddedBefore;
  return !screen.treebanks.empty();
}

val treebanksToKeep() {
  if (!std::exchange(screen.areTreebanksChanged, false))
    return val::undefined();

  auto files = val::array();
  for (const auto& treebank : screen.treebanks) {
    auto each = val::object();
    each.set("name", treebank.name);
    each.set("file", *treebank.file);
    files.call<void>("push", each);
  }
  auto out = val::object();
  out.set("book", screen.openedBook);
  out.set("files", files);
  return out;
}

bool setTreebanksKept(const unsigned book, const bool areKept) {
  return book == screen.openedBook && std::exchange(screen.areTreebanksKept, areKept) != areKept;
}

bool setKept(const bool isKept) { return std::exchange(screen.areBooksKept, isKept) != isKept; }

bool setDay(const bool isDay) { return std::exchange(screen.isDay, isDay) != isDay; }

void setForgetful(const bool isForgetful) { screen.isForgetfulBrowser = isForgetful; }

void leave() { Site::keepDraft(screen); }

val toDownload() {
  const auto file = std::exchange(screen.download, std::nullopt);
  if (!file)
    return val::undefined();

  auto out = val::object();
  out.set("name", file->name);
  out.set("text", file->text);
  return out;
}

} // namespace

EMSCRIPTEN_BINDINGS(sager_site) {
  emscripten::function("kinds", &kinds);
  emscripten::function("styles", &styles);
  emscripten::function("draw", &draw);
  emscripten::function("press", &press);
  emscripten::function("pressText", &pressText);
  emscripten::function("look", &look);
  emscripten::function("lift", &lift);
  emscripten::function("letGo", &letGo);
  emscripten::function("toDownload", &toDownload);
  emscripten::function("bring", &bring);
  emscripten::function("start", &start);
  emscripten::function("readingAt", &readingAt);
  emscripten::function("leaveAt", &leaveAt);
  emscripten::function("toKeep", &toKeep);
  emscripten::function("openedBook", &openedBook);
  emscripten::function("bringTreebanks", &bringTreebanks);
  emscripten::function("treebanksToKeep", &treebanksToKeep);
  emscripten::function("setTreebanksKept", &setTreebanksKept);
  emscripten::function("setKept", &setKept);
  emscripten::function("setDay", &setDay);
  emscripten::function("setForgetful", &setForgetful);
  emscripten::function("leave", &leave);
  emscripten::function("type", &type);
  emscripten::function("spotOf", &spotOf);
  emscripten::function("readTo", &readTo);
  emscripten::function("pressKey", &pressKey);
  emscripten::function("take", &take);
}
