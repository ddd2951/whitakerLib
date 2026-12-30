#pragma once

#include <compare>
#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// INFO: What the page is, as plain data. C++ fills a Page, and the site's JavaScript only draws it and sends presses
//  back.
namespace Site {

// INFO: The text of an a is where it goes, a space, and what it says. A file is an input that takes one.
enum class Kind : std::uint32_t {
  div,
  span,
  button,
  a,
  input,
  textarea,
  file,
};

inline constexpr std::string_view kKindTags[] = {
    "div", "span", "button", "a", "input", "textarea", "file",
};
static_assert(std::size(kKindTags) == std::to_underlying(Kind::file) + 1);

enum class Style : std::uint8_t {
  chosen,
  dim,
  gist,
  head,
  name,
  on,
  rows,
  sub,
  unknown,
  w,
  wlibCount,
  wlibGrammar,
  wlibMeaning,
  wlibPart,
  siteScreen,
  siteTop,
  siteTitle,
  siteButtons,
  siteHold,
  siteMain,
  siteStrip,
  siteWide,
  sitePassage,
  siteParagraph,
  siteText,
  sitePanel,
  siteTabs,
  siteMenu,
  siteSentence,
  siteColumn,
  siteGloss,
  siteCrossed,
  siteLinks,
  siteRow,
  siteCard,
  sitePart,
  siteHeld,
  siteLand,
  siteAsk,
  siteFewer,
  siteDrag,
  sitePeek,
  siteWords,
  siteTerminal,
  siteHistory,
  siteWindow,
  siteSlot,
  siteParts,
  siteLift,
  siteSearch,
  siteFound,
  siteSearched,
  siteEntry,
  siteAttached,
  siteTracks,
  siteTrack,
  siteDifferences,
};

// NOTE: In Style's order, which only the count is checked for.
inline constexpr std::string_view kStyleNames[] = {
    "chosen",
    "dim",
    "gist",
    "head",
    "name",
    "on",
    "rows",
    "sub",
    "unknown",
    "w",
    "wlib-count",
    "wlib-grammar",
    "wlib-meaning",
    "wlib-part",
    "site-screen",
    "site-top",
    "site-title",
    "site-buttons",
    "site-hold",
    "site-main",
    "site-strip",
    "site-wide",
    "site-passage",
    "site-paragraph",
    "site-text",
    "site-panel",
    "site-tabs",
    "site-menu",
    "site-sentence",
    "site-column",
    "site-gloss",
    "site-crossed",
    "site-links",
    "site-row",
    "site-card",
    "site-part",
    "site-held",
    "site-land",
    "site-ask",
    "site-fewer",
    "site-drag",
    "site-peek",
    "site-words",
    "site-terminal",
    "site-history",
    "site-window",
    "site-slot",
    "site-parts",
    "site-lift",
    "site-search",
    "site-found",
    "site-searched",
    "site-entry",
    "site-attached",
    "site-tracks",
    "site-track",
    "site-differences",
};
static_assert(std::size(kStyleNames) == std::to_underlying(Style::siteDifferences) + 1);

using StyleBits = std::uint64_t;
static_assert(std::to_underlying(Style::siteDifferences) < 64);

constexpr StyleBits stylesOf(const std::same_as<Style> auto... styles) {
  return ((StyleBits{1} << std::to_underlying(styles)) | ... | StyleBits{});
}

inline constexpr std::uint32_t kNone = 0xffffffff;

// INFO: text and event are places in the Page's lists. The children follow the Node, each with its own after it.
struct Node {
  Kind kind{};
  std::uint32_t text{kNone};
  std::uint32_t event{kNone};
  std::uint32_t children{};
  StyleBits styles{};
};
static_assert(std::has_unique_object_representations_v<Node>);

// INFO: Which sentence of the open book, and which word in it, both from 0.
struct Place {
  std::uint32_t sentence{};
  std::uint32_t word{};
  friend auto operator<=>(const Place&, const Place&) = default;
};

enum class Menu : std::uint8_t {
  none,
  addText,
  library,
  decks,
  annotations,
  help,
};

enum class Tab : std::uint8_t {
  cards,
  history,
  terminal,
  annotations,
};

// INFO: Not all of them are pressed. stay only marks the open sentence, and liftPart is for a drag.
enum class Press : std::uint8_t {
  stay,
  openMenu,
  widenMenus,
  switchDay,
  openTab,
  minimise,
  pickFile,
  writePasted,
  openPasted,
  openBook,
  pickWord,
  minimiseSentence,
  writeGloss,
  chooseRow,
  crossRow,
  writeLines,
  goTo,
  openGroup,
  findSingleWord,
  holdCard,
  askWord,
  putBack,
  play,
  download,
  removeBook,
  removeTreebank,
  goToSentence,
  downloadCards,
  removeCards,
  newCard,
  changeCard,
  closeCard,
  nameCard,
  pickPart,
  liftPart,
  putPart,
  takePart,
  turnPart,
  setEffect,
  setArch,
  setDeck,
  saveCard,
  saveCopy,
};

enum class Find : std::uint8_t {
  typed,
  inYourBook,
  fromWords,
  before,
  close,
  fold,
  more,
  occurrence,
};

enum class Side : std::uint8_t {
  entry,
  form,
};

enum class Slot : std::uint8_t {
  a,
  b,
  both,
};

// INFO: A finger can't be held over a button to see what it would do. With look the first tap shows that, and the
//  second presses.
enum class Tap : std::uint8_t {
  press,
  look,
};

struct Event {
  Press press{};
  Tap tap{};

  Menu menu{};
  Tab tab{};
  Find find{};
  Place place{};

  // INFO: What writeGloss writes, or kNone when the reader writes it.
  std::uint32_t text{kNone};

  Side side{};
  // INFO: Which one of its kind: a reading, book, deck, part, answer or step.
  std::uint32_t row{};
  Slot slot{};
  // INFO: A card of the deck in row, or kNone for the whole deck. With row kNone it is one of the site's own.
  std::uint32_t card{kNone};

  friend bool operator==(const Event&, const Event&) = default;
};

// INFO: plain and faded go from side to side, and faded is ruled out. The others go over or under both.
enum class LineLook : std::uint32_t {
  plain,
  faded,
  arc,
  preview,
  under,
  underPreview,
};

struct Line {
  std::uint32_t from{};
  std::uint32_t to{};
  std::uint32_t within{};
  LineLook look{};
};
static_assert(std::has_unique_object_representations_v<Line>);

// INFO: Fills the Node within from side to side, as if it were as wide as the number in width.
struct Bar {
  std::uint32_t within{};
  std::uint32_t from{};
  std::uint32_t to{};
  std::uint32_t width{};
};
static_assert(std::has_unique_object_representations_v<Bar>);

struct Page {
  std::vector<Node> nodes{};
  std::vector<std::string> texts{};
  std::vector<Event> events{};
  std::vector<Line> lines{};
  std::vector<Bar> bars{};
};

inline std::uint32_t putText(Page& page, std::string text) {
  page.texts.push_back(std::move(text));
  return std::uint32_t(page.texts.size() - 1);
}

inline std::uint32_t putEvent(Page& page, const Event& event) {
  page.events.push_back(event);
  return std::uint32_t(page.events.size() - 1);
}

} // namespace Site
