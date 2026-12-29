#include "find_single_word.hpp"

#include "boxes.hpp"
#include "buttons_and_menus.hpp"
#include "reading_window.hpp"
#include "shelf_of_books.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <ranges>
#include <span>
#include <unordered_map>
#include <utility>

namespace Site {
namespace {

constexpr std::size_t kSentencesShownPerPress = 100;

std::vector<whitaker::ReadingDetail> lookUpReadings(whitaker::Result& lookup, const std::string_view word) {
  std::vector<whitaker::ReadingDetail> out{};
  if (whitaker::analyze(lookup, word, whitaker::Marks::folded) != whitaker::Status::ok)
    return out;
  for (std::size_t each = 0; each < whitaker::readings(lookup).size(); ++each)
    out.push_back(whitaker::detail(lookup, whitaker::WordIndex{0}, each));
  return out;
}

TakenApart takeApart(const whitaker::Result& lookup, const std::size_t reading, const latin::Route route) {
  const auto word = whitaker::pieces(lookup, whitaker::WordIndex{0}, reading);
  TakenApart out{.isShortened = route == latin::Route::syncope};
  for (const auto& piece : std::span{word.pieces}.first(word.pieceCount))
    out.pieces.push_back({{word.text + piece.begin, piece.size}, piece.kind, piece.addon});
  return out;
}

// INFO: What a dictionary word is, for a reader who does not know the codes: N (2nd) M is noun, 2nd declension,
//  masculine.
// NOTE: WORDS has the 4th conjugation, fero and fio as variants of its 3rd, and old forms like servassit in an 8th, where
//  the variant is the conjugation. Its other classes say nothing to a reader.
// TODO: Which conjugation a verb has is for the library to say, as formatParts in dictionary_form.cpp has the same rule.
//  It should live in a header of helpers that is not a part of the API, together with label, name and packGrammar from
//  latin_generated.hpp and with latin_describe.hpp.
std::string inPlainWords(const whitaker::ReadingDetail& reading) {
  using latin::Part;
  constexpr std::string_view kOrdinals[] = {"", "1st", "2nd", "3rd", "4th", "5th"};
  const auto& word = reading.dictionaryWord;
  const unsigned which = word.which.value;

  std::string out{};
  const auto add = [&](const std::string_view text) {
    if (text.empty())
      return;
    if (!out.empty())
      out += ", ";
    out += text;
  };

  switch (word.part) {
    case Part::noun:
      add("noun");
      if (which != 0 && which < std::size(kOrdinals))
        add(std::string{kOrdinals[which]} + " declension");
      add(word.gender == latin::Gender::common ? "masculine or feminine" : labelOf(word.gender));
      return out;

    case Part::adjective:
      add("adjective");
      add(which == 1 ? "1st and 2nd declension" : which == 3 ? "3rd declension" : "");
      return out;

    case Part::verb: {
      const latin::VerbKind kind{word.kind.value};
      const unsigned variant = word.variant.value;
      const unsigned conjugation = which == 8                   ? variant
                                   : which == 3 && variant == 4 ? 4
                                   : which <= 3 && variant == 1 ? which
                                                                : 0;
      add("verb");
      add(conjugation == 0 ? "irregular" : std::string{kOrdinals[conjugation]} + " conjugation");
      if (kind == latin::VerbKind::deponent || kind == latin::VerbKind::semideponent)
        add(labelOf(kind));
      return out;
    }

    case Part::preposition:
      return "preposition with the " + std::string{labelOf(reading.form.grammar.caseOf)};
    case Part::pronoun:
      return pronounOf(latin::PronounKind{word.kind.value});
    case Part::packon:
      return pronounOf(latin::PackonKind{word.kind.value});
    case Part::any:
    case Part::adverb:
    case Part::numeral:
    case Part::conjunction:
    case Part::interjection:
    case Part::supine:
    case Part::participle:
    case Part::none:
      return std::string{labelOf(word.part)};
  }
  return out;
}

void addOrJoin(std::vector<Form>& forms, const Form& form) {
  const auto same = std::ranges::find(forms, form.rest, &Form::rest);
  if (same == forms.end())
    forms.push_back(form);
  else
    same->first += ", " + form.first;
}

bool isGuess(const whitaker::ReadingDetail& reading) {
  using latin::AddonKind;
  using latin::Route;
  const auto addons = std::span{reading.addons}.first(reading.addonCount);
  const auto isPrefixOrSuffix = [](const whitaker::AddonStep& each) {
    return each.kind == AddonKind::prefix || each.kind == AddonKind::suffix;
  };
  return reading.route == Route::slur || reading.route == Route::wordMod ||
         std::ranges::any_of(addons, isPrefixOrSuffix);
}

// INFO: The dictionary words it can come from, the common ones first.
std::vector<FoundEntry> entriesOf(whitaker::Result& lookup, const std::string_view word) {
  const auto readings = lookUpReadings(lookup, word);
  if (readings.empty())
    return {};

  const auto choices = choicesOf(lookup, whitaker::WordIndex{0});
  std::vector<FoundEntry> out{};
  for (const auto& entry : choices.entries)
    out.push_back({.entry = entry});
  for (const auto& [entry, form] : choices.pairs)
    addOrJoin(out[entry].forms, choices.forms[form]);

  for (std::size_t each = 0; each < readings.size(); ++each) {
    const auto& reading = readings[each];
    auto& found = out[rowOf(choices, Side::entry, each)];
    found.frequency = reading.dictionaryWord.frequency;
    found.inPlainWords = inPlainWords(reading);
    found.isGuessed = found.isGuessed && isGuess(reading);
    if (auto apart = takeApart(lookup, each, reading.route); !std::ranges::contains(found.takenApart, apart))
      found.takenApart.push_back(std::move(apart));
  }

  // NOTE: The first Frequency means unknown, so it would be sorted before the common ones.
  std::ranges::stable_sort(out, {}, [](const FoundEntry& each) {
    return each.frequency == latin::Frequency{} ? std::numeric_limits<int>::max() : int(each.frequency);
  });
  return out;
}

std::string_view spellingAt(const std::string_view line, const Sager::WordAt word) {
  return line.substr(word.begin, word.end - word.begin);
}

bool isSameSentence(const Occurrence& a, const Occurrence& b) {
  return a.book == b.book && a.place.sentence == b.place.sentence;
}

void forEachWord(const Books& books, const auto& act) {
  for (std::uint32_t book = 0; book < books.size(); ++book) {
    const std::string_view text = books[book].text;
    std::uint32_t sentence = 0;
    for (auto at = Sager::sentenceAfter(text, 0); at; at = Sager::sentenceAfter(text, *at), ++sentence) {
      const auto line = Sager::sentenceTextAt(text, *at);
      const auto read = line.substr(0, Sager::kMostText);
      std::uint32_t number = 0;
      for (auto next = Sager::nextWord(read, 0); next && number < Sager::kMostWords;
           next = Sager::nextWord(read, next->end), ++number)
        act(Occurrence{.book = book, .place = {.sentence = sentence, .word = number}}, line, *next);
    }
  }
}

// INFO: Every word that could be the same dictionary word, so viros is found by virum. A word the library does not
//  know is found by its spelling.
std::vector<FoundSentence> sentencesWith(const Books& books, const std::string_view word) {
  whitaker::Result lookup{};
  std::vector<whitaker::DictionaryWordId> wanted{};
  for (const auto& reading : lookUpReadings(lookup, word))
    if (reading.dictionaryWordId != whitaker::kNoDictionaryWord)
      wanted.push_back(reading.dictionaryWordId);

  const auto isWanted = [&](const std::string_view spelling) {
    return Sager::isSameWithoutMarks(spelling, word) ||
           std::ranges::any_of(lookUpReadings(lookup, spelling), [&](const whitaker::ReadingDetail& reading) {
             return std::ranges::contains(wanted, reading.dictionaryWordId);
           });
  };

  std::vector<FoundSentence> out{};
  std::unordered_map<std::string_view, bool> wantedSpellings{};
  forEachWord(books, [&](const Occurrence& here, const std::string_view line, const Sager::WordAt at) {
    const auto spelling = spellingAt(line, at);
    const auto [known, isNew] = wantedSpellings.try_emplace(spelling);
    if (isNew)
      known->second = isWanted(spelling);
    if (!known->second)
      return;
    if (out.empty() || !isSameSentence(out.back().first, here))
      out.push_back({.first = here, .text = std::string{line}});
    out.back().words.push_back(at);
  });
  return out;
}

std::string inSmallLetters(const std::string_view word) {
  std::string out = Sager::withoutMarks(word);
  for (char& letter : out)
    if (letter >= 'A' && letter <= 'Z')
      letter = char(letter - 'A' + 'a');
  return out;
}

// INFO: Every spelling that is one letter away: one too many, one missing, a wrong one, or two that changed places.
std::vector<std::string> oneLetterAway(const std::string_view word) {
  // INFO: No j or w, as a u and an i find the same words.
  constexpr std::string_view kLetters = "abcdefghiklmnopqrstuvxyz";
  std::vector<std::string> out{};
  for (std::size_t at = 0; at <= word.size(); ++at) {
    const std::string before{word.substr(0, at)};
    const auto after = word.substr(at);
    for (const char letter : kLetters) {
      out.push_back(before + letter + std::string{after});
      if (!after.empty())
        out.push_back(before + letter + std::string{after.substr(1)});
    }
    if (!after.empty())
      out.push_back(before + std::string{after.substr(1)});
    if (after.size() > 1)
      out.push_back(before + after[1] + after[0] + std::string{after.substr(2)});
  }
  std::ranges::sort(out);
  out.erase(std::ranges::unique(out).begin(), out.end());
  std::erase(out, word);
  return out;
}

// INFO: How rare its most common plain reading is, word and ending both. Nothing when it has none.
std::optional<int> rarityOf(whitaker::Result& lookup, const std::string_view word) {
  std::optional<int> out{};
  for (const auto& reading : lookUpReadings(lookup, word)) {
    const auto frequency = reading.dictionaryWord.frequency;
    if (reading.addonCount != 0 || reading.route != latin::Route::direct || frequency == latin::Frequency{})
      continue;
    const auto rarity = std::max(int(frequency), int(reading.form.inflectionFrequency));
    out = std::min(out.value_or(rarity), rarity);
  }
  return out;
}

struct Suggestion {
  std::size_t timesInBooks{};
  int rarity{};
};

// INFO: What a mistyped word could have been. Those in the reader's own books start with the most used, and those only
//  the dictionary has with the most common. A guessed word that stands in a book is no typo, and has none.
Suggestions suggestionsFor(whitaker::Result& lookup, const Books& books, const std::string_view word,
                           const Known known) {
  constexpr std::size_t kMostOfEach = 5;
  const auto typed = inSmallLetters(word);
  // INFO: Too long to be one letter away from a word.
  if (typed.size() > whitaker::kMaxWordLength + 1)
    return {};

  std::map<std::string, Suggestion> tried{};
  for (const auto& spelling : oneLetterAway(typed))
    if (const auto rarity = rarityOf(lookup, spelling))
      tried[spelling] = {.rarity = *rarity};

  bool isInBook = false;
  forEachWord(books, [&](const Occurrence&, const std::string_view line, const Sager::WordAt at) {
    const auto small = inSmallLetters(spellingAt(line, at));
    isInBook = isInBook || small == typed;
    if (const auto same = tried.find(small); same != tried.end())
      ++same->second.timesInBooks;
  });
  if (known == Known::guessed && isInBook)
    return {};

  std::vector<std::pair<std::string, Suggestion>> found{tried.begin(), tried.end()};
  std::ranges::stable_sort(
      found,
      [](const Suggestion& a, const Suggestion& b) {
        return a.timesInBooks != b.timesInBooks ? a.timesInBooks > b.timesInBooks : a.rarity < b.rarity;
      },
      &std::pair<std::string, Suggestion>::second);

  Suggestions out{};
  // INFO: uirum and virum are the same word to the library.
  const auto withoutV = [](std::string spelling) {
    std::ranges::replace(spelling, 'v', 'u');
    return spelling;
  };
  for (const auto& [spelling, suggestion] : found) {
    auto& row = suggestion.timesInBooks != 0 ? out.inYourBook : out.fromWords;
    const auto same = withoutV(spelling);
    const bool isListed =
        std::ranges::contains(out.inYourBook, same, withoutV) || std::ranges::contains(out.fromWords, same, withoutV);
    if (row.size() < kMostOfEach && !isListed)
      row.push_back(spelling);
  }
  return out;
}

Known knownBy(const std::vector<FoundEntry>& entries) {
  if (entries.empty())
    return Known::no;
  return std::ranges::all_of(entries, &FoundEntry::isGuessed) ? Known::guessed : Known::yes;
}

FoundWord lookUp(const Books& books, const std::string_view word) {
  whitaker::Result lookup{};
  FoundWord out{.spelling = std::string{word}, .entries = entriesOf(lookup, word)};
  out.known = knownBy(out.entries);
  if (out.known != Known::yes)
    out.didYouMean = suggestionsFor(lookup, books, word, out.known);
  return out;
}

void lookUpTyped(SingleWord& single, const Books& books) {
  auto& [typed, found, foundBefore] = single;
  const auto word = Sager::nextWord(typed, 0);
  if (!word) {
    found.reset();
    foundBefore.clear();
    return;
  }

  const auto spelling = spellingAt(typed, *word);
  if (found && found->spelling != spelling)
    foundBefore.push_back(found->spelling);
  found = lookUp(books, spelling);
}

Event pressOf(const Find find, const std::uint32_t row = 0) {
  return {.press = Press::findSingleWord, .find = find, .row = row};
}

StyleBits colourOf(const whitaker::PieceKind kind) {
  using whitaker::PieceKind;
  return stylesOf(kind == PieceKind::stem     ? Style::wlibPart
                  : kind == PieceKind::ending ? Style::wlibGrammar
                                              : Style::siteAttached);
}

std::string_view withoutLastMark(const std::string_view meaning) {
  return meaning.substr(0, meaning.find_last_not_of("; ") + 1);
}

// INFO: A title is vir, viri  N (2nd) M. One without a comma has nothing to add, as et.
std::string whatItIs(const Piece& piece, const std::string_view title) {
  using whitaker::PieceKind;
  if (piece.kind == PieceKind::ending)
    return "ending";
  if (piece.kind == PieceKind::stem) {
    const auto forms = title.substr(0, title.find("  "));
    return forms.contains(',') ? "stem of " + std::string{forms} : "stem";
  }
  const char* const meaning = whitaker::addonMeaning(piece.addon);
  return meaning ? std::string{withoutLastMark(meaning)} : std::string{};
}

void drawTakenApart(Page& page, const std::uint32_t parent, const TakenApart& apart, const std::string_view title) {
  const auto word = box(page, parent, {});
  for (const auto& piece : apart.pieces)
    span(page, word, piece.text, colourOf(piece.kind));
  if (apart.isShortened)
    span(page, word, ", shortened", stylesOf(Style::dim));

  if (apart.pieces.size() < 2)
    return;
  for (const auto& piece : apart.pieces) {
    const auto line = box(page, parent, {});
    span(page, line, piece.text + ' ', colourOf(piece.kind));
    span(page, line, whatItIs(piece, title), stylesOf(Style::dim));
  }
}

void drawEntry(Page& page, const std::uint32_t parent, const FoundEntry& found) {
  const auto& [title, meaning] = found.entry;
  const auto at = box(page, parent, stylesOf(Style::siteEntry));

  const auto means = box(page, at, {});
  textLine(page, means, title, stylesOf(Style::wlibPart));
  if (found.inPlainWords != title)
    textLine(page, means, found.inPlainWords, stylesOf(Style::dim));
  textLine(page, means, withoutLastMark(meaning));

  const auto canBe = box(page, at, {});
  for (const auto& apart : found.takenApart)
    drawTakenApart(page, canBe, apart, title);
  for (const auto& [first, rest] : found.forms) {
    const auto form = box(page, canBe, {});
    span(page, form, first + ' ', stylesOf(Style::wlibGrammar));
    span(page, form, rest, stylesOf(Style::dim));
  }
}

void drawSuggestions(Page& page, const std::uint32_t parent, const std::string_view says, const Find find,
                     const std::vector<std::string>& spellings) {
  if (spellings.empty())
    return;
  const auto row = box(page, parent, stylesOf(Style::siteButtons));
  span(page, row, says, stylesOf(Style::name));
  for (std::uint32_t each = 0; each < spellings.size(); ++each)
    button(page, row, {spellings[each], pressOf(find, each)});
}

std::string_view howKnown(const FoundWord& found) {
  const bool hasSuggestions = !found.didYouMean.inYourBook.empty() || !found.didYouMean.fromWords.empty();
  switch (found.known) {
    case Known::yes:
      return {};
    case Known::guessed:
      return hasSuggestions ? "Or did you mean" : "";
    case Known::no:
      return hasSuggestions ? "The library does not know this word, but did you mean"
                            : "The library does not know this word.";
  }
  return {};
}

void drawSentence(Page& page, const std::uint32_t parent, const FoundSentence& found, const bool isOpen) {
  auto event = pressOf(Find::occurrence, found.first.book);
  event.place = found.first.place;
  const auto row =
      add(page, parent,
          {.kind = Kind::button, .event = putEvent(page, event), .styles = isOpen ? stylesOf(Style::on) : StyleBits{}});

  std::size_t written = 0;
  for (const auto word : found.words) {
    span(page, row, withBreaks(found.text, written, word.begin));
    span(page, row, spellingAt(found.text, word), stylesOf(Style::name));
    written = word.end;
  }
  span(page, row, withBreaks(found.text, written, found.text.size()));
}

void drawSentences(Page& page, const std::uint32_t parent, const Books& books, const FoundWord& found,
                   const Occurrence& open) {
  const auto bookOf = [](const FoundSentence& each) { return each.first.book; };
  const auto isSameBook = [&](const FoundSentence& a, const FoundSentence& b) { return bookOf(a) == bookOf(b); };
  const auto shown = *found.sentences | std::views::take(found.sentencesShown);
  for (const auto inBook : shown | std::views::chunk_by(isSameBook)) {
    const auto book = bookOf(inBook.front());
    const auto count = std::ranges::count(*found.sentences, book, bookOf);
    textLine(page, parent, std::string{titleOf(books[book].text)} + "  " + std::to_string(count), stylesOf(Style::dim));
    for (const auto& each : inBook)
      drawSentence(page, parent, each, isSameSentence(each.first, open));
  }
}

void drawOccurrences(Page& page, const std::uint32_t parent, const Books& books, const FoundWord& found,
                     const Occurrence& open) {
  const auto& sentences = found.sentences;
  const auto shown = found.sentencesShown;
  const bool isFolded = shown == 0;
  const auto count = sentences ? sentences->size() : 0;
  const auto fold = box(page, parent, stylesOf(Style::siteButtons));
  if (!sentences || count != 0)
    button(page, fold, {isFolded ? "\u25b8" : "\u25be", pressOf(Find::fold)});
  textLine(page, fold, "Occurrences in your books" + (sentences ? "  " + std::to_string(count) : ""));
  if (isFolded || count == 0)
    return;

  drawSentences(page, box(page, parent, stylesOf(Style::siteFound)), books, found, open);
  if (count > shown)
    button(page, box(page, parent, stylesOf(Style::siteButtons)),
           {std::to_string(count - shown) + " more", pressOf(Find::more)});
}

void drawSearchBox(Page& page, const std::uint32_t parent, const std::string& typed) {
  const auto at = box(page, parent, stylesOf(Style::siteSearch));
  span(page, at, "Search single word", stylesOf(Style::dim));
  add(page, at, {.kind = Kind::input, .text = putText(page, typed), .event = putEvent(page, pressOf(Find::typed))});
  button(page, at, {"Search", pressOf(Find::typed)});
}

} // namespace

void feed(SingleWord& single, const Books& books, const std::string_view word) {
  single.typed = word;
  if (single.found)
    lookUpTyped(single, books);
}

std::optional<Occurrence> press(SingleWord& single, const Books& books, const Event& event) {
  auto& [typed, found, foundBefore] = single;
  if (event.find != Find::typed && !found)
    return {};

  const auto lookUpSuggested = [&](const std::vector<std::string>& spellings) {
    if (event.row >= spellings.size())
      return;
    typed = spellings[event.row];
    lookUpTyped(single, books);
  };

  switch (event.find) {
    case Find::typed:
      lookUpTyped(single, books);
      return {};
    case Find::inYourBook:
      lookUpSuggested(found->didYouMean.inYourBook);
      return {};
    case Find::fromWords:
      lookUpSuggested(found->didYouMean.fromWords);
      return {};
    case Find::before:
      if (foundBefore.empty())
        return {};
      typed = std::move(foundBefore.back());
      foundBefore.pop_back();
      found = lookUp(books, typed);
      return {};
    case Find::close:
      single = {};
      return {};
    case Find::fold:
      if (!found->sentences)
        found->sentences = sentencesWith(books, found->spelling);
      found->sentencesShown = found->sentencesShown == 0 ? kSentencesShownPerPress : 0;
      return {};
    case Find::more:
      found->sentencesShown += kSentencesShownPerPress;
      return {};
    case Find::occurrence:
      return Occurrence{.book = event.row, .place = event.place};
  }
  return {};
}

void booksChanged(SingleWord& single, const Books& books) {
  if (single.found && single.found->sentences)
    single.found->sentences = sentencesWith(books, single.found->spelling);
}

void draw(Page& page, const std::uint32_t parent, const SingleWord& single, const Books& books,
          const Occurrence& open) {
  drawSearchBox(page, parent, single.typed);
  if (!single.found)
    return;
  const auto& found = *single.found;

  const auto at = box(page, parent, stylesOf(Style::siteSearched));
  const auto head = box(page, at, stylesOf(Style::siteButtons));
  if (!single.foundBefore.empty())
    button(page, head, {"\u2039", pressOf(Find::before)});
  textLine(page, head, found.spelling, stylesOf(Style::name));
  button(page, head, {buttons::kCross, pressOf(Find::close)});

  for (const auto& each : found.entries)
    drawEntry(page, at, each);
  if (const auto says = howKnown(found); !says.empty())
    textLine(page, at, says, stylesOf(Style::dim));
  drawSuggestions(page, at, "In your books", Find::inYourBook, found.didYouMean.inYourBook);
  drawSuggestions(page, at, "Constructed from words", Find::fromWords, found.didYouMean.fromWords);

  drawOccurrences(page, at, books, found, open);
}

} // namespace Site
