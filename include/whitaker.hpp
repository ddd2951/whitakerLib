#pragma once

// INFO: The library's public API. C++23.
//  The web reader shows the C++, C, Python and JavaScript APIs and is the recommended place to read and understand
//  them.
//
//  What every call here promises, so the declarations below only say where they differ:
//  - Data is plain data: structs of values you may copy freely. The one owner is Result; the functions read it.
//  - Ids (a dictionary word's, an add-on's, a spelling rule's) index this build's dictionary image: valid only with the
//    library that gave them.
//  - A WordId is a word's place in its Result, valid only in that Result.
//  - What a call lends (a span, a spelling, rows) lives in the Result and goes stale on its next analyze, append or
//    clear. Strings returned as const char* belong to the library and live as long as the program.
//  - Past the last word or reading, and for an unknown id, a call gives the empty value: "", 0, false, null or a
//    zeroed struct. It never reads out of range.
//  - No call throws. Only analyze, append and clone allocate; when memory runs out they say so (OutOfMemory, or an
//    empty clone).
//  - Calls on different Results run in parallel. One Result may be read by any number of threads at once, but not
//    while one of them analyzes, appends or clears it. The dictionary is read-only and shared; each thread's lookup
//    scratch is its own.

#include <dictionary_form_capacity.hpp>
#include <latin_generated.hpp>
#include <word_source_config.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

#define WHITAKER_TAG(name) WHITAKER_TAG_##name

#if defined(_WIN32) && defined(WHITAKER_BUILDING)
#define WHITAKER_TAG_api __declspec(dllexport)
#elif defined(_WIN32)
#define WHITAKER_TAG_api __declspec(dllimport)
#elif defined(__GNUC__)
#define WHITAKER_TAG_api __attribute__((visibility("default")))
#else
#define WHITAKER_TAG_api
#endif

// INFO: The tags gen reads to write the bindings.
// NOTE: Without reflection the binding tags are empty, so this header stays C++23.
#ifdef __cpp_impl_reflection
namespace whitaker::tag {
struct Bind {};
struct Hide {};
inline constexpr Bind bind;
inline constexpr Hide hide;
} // namespace whitaker::tag
#define WHITAKER_TAG_bind [[= ::whitaker::tag::bind]]
#define WHITAKER_TAG_hide [[= ::whitaker::tag::hide]]
#else
#define WHITAKER_TAG_bind
#define WHITAKER_TAG_hide
#endif

namespace whitaker {

inline constexpr char kVersion[] = "0.4.3";
inline constexpr std::size_t kMaxWordLength = 24;
// INFO: A meaning has up to kMaxMeaningLength characters. The extra space lets the decoder copy a full block for the
//  last piece.
inline constexpr std::size_t kMaxMeaningLength = 92;
inline constexpr std::size_t kMeaningBytes = 108;

enum class Status : unsigned char {
  ok,
  invalidArgument,
  inputTooLong,
  outOfMemory,
};

// INFO: Whether a word is read as written, or with its long marks, diaereses, accents and ligatures made plain first
//  (amō as amo, poëta as poeta, cæsar as caesar). WORDS has no vowel length, so a mark never chooses a reading.
enum class Marks : unsigned char {
  kept,
  folded,
};
static_assert(Marks{} == Marks::kept, "the bindings' default is Marks{}");

struct AddonStep {
  std::uint16_t id{};
  latin::AddonKind kind{};
};
static_assert(std::is_trivially_copyable_v<AddonStep>);

// INFO: DICTLINE's words first, then UNIQUES', from kFirstUnique.
enum class DictionaryWordId : std::uint16_t {};
inline constexpr DictionaryWordId kFirstUnique{word_source::kDictlineEntries + 1};
inline constexpr DictionaryWordId kNoDictionaryWord{0xFFFF};

// INFO: One of a dictionary word's stems: its key, 1 to 4 as a reading's stemKey (0 for a unique's one stem), and
//  its spelling as DICTLINE or UNIQUES spells it.
struct Stem {
  std::uint8_t key{};
  char spelling[kMaxWordLength + 1]{};
};
static_assert(std::is_trivially_copyable_v<Stem>);

// INFO: A dictionary word's stems, by key, spelled as DICTLINE or UNIQUES spells them; a key with no stem has none
//  here.
struct DictionaryWordStems {
  Stem stems[4]{};
  std::uint8_t count{};
};
static_assert(std::is_trivially_copyable_v<DictionaryWordStems>);

// INFO: WORDS' dictionary form, including its grammar labels, NUL-terminated.
struct DictionaryForm {
  char text[kMaxDictionaryFormLength + 1]{};
};
static_assert(std::is_trivially_copyable_v<DictionaryForm>);

// INFO: How a reading was reached besides the dictionary: a restored syncope, an adverb made from an adjective.
struct Derivation {
  latin::Syncope syncope : 3;
  bool adverb : 1;
};
static_assert(sizeof(Derivation) == 1);
static_assert(std::is_trivially_copyable_v<Derivation>);

// INFO: The stem spelling and inflection for a reading.
//  ending is empty when absent; spellingRuleId is 0 when no spelling rule was used.
struct Form {
  char stemSpelling[kMaxWordLength + 1]{};
  char ending[kMaxWordLength + 1]{};
  latin::Analysis grammar{};
  latin::Age inflectionAge{};
  latin::Frequency inflectionFrequency{};
  Derivation derivation{};
  std::uint8_t spellingRuleId{};
};
static_assert(std::is_trivially_copyable_v<Form>);

enum class WordId : std::size_t {};

struct WordOffsets {
  std::size_t firstReading{};
  std::size_t firstData{};
};

static_assert(std::is_trivially_copyable_v<WordOffsets>);

struct SpellingRule {
  const char* first{};
  const char* second{};
  bool reversed{};
  bool slur{};
  latin::SpellingKind kind{};
};
static_assert(std::is_trivially_copyable_v<SpellingRule>);

// INFO: One reading, packed; detail() unpacks it.
using Reading = latin::packed::Reading;
static_assert(sizeof(Reading) == 8);
static_assert(std::is_trivially_copyable_v<Reading>);

// INFO: One reading, decoded. For a Roman numeral, meaning is "as a ROMAN NUMERAL;", dictionaryWord.numeralValue
//  holds the value, and dictionaryWordId is kNoDictionaryWord.
struct ReadingDetail {
  latin::DictionaryWord dictionaryWord{};
  DictionaryWordId dictionaryWordId{};
  Form form{};
  char meaning[kMeaningBytes]{};
  const char* partName{};
  AddonStep addons[kMaxWordLength / 2]{};
  std::uint8_t addonCount{};
  latin::Route route{};
  // INFO: Stem key from INFLECTS, 1 to 4; 0 when unavailable.
  std::uint8_t stemKey{};
};

static_assert(std::is_trivially_copyable_v<ReadingDetail>);
static_assert(sizeof(ReadingDetail) <= 256);

// INFO: One row of a batch: one per reading, or one with no reading for a word that has none.
struct Row {
  WordId word{};
  std::string_view spelling{};
  bool trimmed{};
  std::optional<Reading> reading{};
};
static_assert(std::is_trivially_copyable_v<Row>);

namespace boundary {
struct Access;
} // namespace boundary

// INFO: Owns the words and readings; allocates on first use.
class Result {
public:
  Result() noexcept = default;
  WHITAKER_TAG(api) ~Result();
  Result(Result&& other) noexcept;
  Result& operator=(Result&& other) noexcept;

  struct Storage;

private:
  WordOffsets* words = nullptr;
  Reading* readings = nullptr;
  unsigned char* data = nullptr;
  std::size_t wordCount = 0;
  std::size_t readingCount = 0;
  Storage* storage = nullptr;

  friend struct boundary::Access;

  friend void swap(Result& a, Result& b) noexcept {
    std::swap(a.words, b.words);
    std::swap(a.readings, b.readings);
    std::swap(a.data, b.data);
    std::swap(a.wordCount, b.wordCount);
    std::swap(a.readingCount, b.readingCount);
    std::swap(a.storage, b.storage);
  }
};

// INFO: The library's own way into the arrays and counts of a Result or a Sentence. A const one gives them read-only.
struct boundary::Access {
  static auto& words(auto& result) noexcept { return result.words; }
  static auto& readings(auto& result) noexcept { return result.readings; }
  static auto& data(auto& result) noexcept { return result.data; }
  static auto& wordCount(auto& result) noexcept { return result.wordCount; }
  static auto& readingCount(auto& result) noexcept { return result.readingCount; }
  static auto& storage(auto& owner) noexcept { return owner.storage; }
  static auto& result(auto& sentence) noexcept { return sentence.result; }
  static auto& disabled(auto& sentence) noexcept { return sentence.disabled; }
  static auto& links(auto& sentence) noexcept { return sentence.links; }
  static auto& linkCount(auto& sentence) noexcept { return sentence.linkCount; }
};

inline Result::Result(Result&& other) noexcept { swap(*this, other); }

inline Result& Result::operator=(Result&& other) noexcept {
  swap(*this, other);
  return *this;
}

static_assert(!std::is_copy_constructible_v<Result>);

// NOTE: Plain arguments: no standard library type crosses the shared library's boundary.
namespace boundary {
// INFO: A word's first data byte: its spelling's size, and whether its readings were trimmed.
inline constexpr unsigned char kSpellingSizeMask = 31;
inline constexpr unsigned char kTrimmedFlag = 32;
static_assert(kMaxWordLength <= kSpellingSizeMask);
[[nodiscard]] WHITAKER_TAG(api) Status read(Result& result, const char* word, std::size_t size, bool replace,
                                            Marks marks) noexcept;
[[nodiscard]] WHITAKER_TAG(api) Status readTrimmed(Result& result, const char* word, std::size_t size,
                                                   Marks marks) noexcept;
[[nodiscard]] WHITAKER_TAG(api) bool cloneInto(const Result& result, Result& copy) noexcept;
} // namespace boundary

// INFO: Replaces the result's words with this one. Unknown words return Ok with no readings.
WHITAKER_TAG(bind) [[nodiscard]] inline Status analyze(Result& result, std::string_view word,
                                                       Marks marks = Marks::kept) noexcept {
  return boundary::read(result, word.data(), word.size(), true, marks);
}

// INFO: As analyze, with only the readings WORDS' trim left out: the rare and archaic endings beside common ones
//  (virum as "of men"). None when trimmed(result, word) after analyze would be false.
WHITAKER_TAG(bind) [[nodiscard]] inline Status analyzeTrimmed(Result& result, std::string_view word,
                                                              Marks marks = Marks::kept) noexcept {
  return boundary::readTrimmed(result, word.data(), word.size(), marks);
}

// INFO: Adds the word after the result's words.
WHITAKER_TAG(bind) [[nodiscard]] inline Status append(Result& result, std::string_view word,
                                                      Marks marks = Marks::kept) noexcept {
  return boundary::read(result, word.data(), word.size(), false, marks);
}

// INFO: Removes all words without freeing the allocated memory.
WHITAKER_TAG(bind) WHITAKER_TAG(api) void clear(Result& result) noexcept;

// INFO: An independent copy.
[[nodiscard]] inline std::optional<Result> clone(const Result& result) noexcept {
  Result copy;
  return boundary::cloneInto(result, copy) ? std::optional<Result>{std::move(copy)} : std::nullopt;
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::size_t wordCount(const Result& result) noexcept {
  return boundary::Access::wordCount(result);
}

// INFO: The word as it was given, NUL-terminated.
WHITAKER_TAG(bind) [[nodiscard]] inline std::string_view spelling(const Result& result, WordId word) noexcept {
  const auto w = std::to_underlying(word);
  if (w >= boundary::Access::wordCount(result))
    return {};
  const auto* data = boundary::Access::data(result) + boundary::Access::words(result)[w].firstData;
  return {reinterpret_cast<const char*>(data + 1), std::size_t(*data & boundary::kSpellingSizeMask)};
}

// INFO: Whether rarer readings of the word were left out, as WORDS does.
WHITAKER_TAG(bind) [[nodiscard]] inline bool trimmed(const Result& result, WordId word) noexcept {
  const auto w = std::to_underlying(word);
  return w < boundary::Access::wordCount(result) &&
         (boundary::Access::data(result)[boundary::Access::words(result)[w].firstData] & boundary::kTrimmedFlag) != 0;
}

[[nodiscard]] inline std::span<const Reading> readings(const Result& result, WordId word) noexcept {
  const auto w = std::to_underlying(word);
  if (w >= boundary::Access::wordCount(result))
    return {};
  const auto first = boundary::Access::words(result)[w].firstReading;
  const auto end = w + 1 < boundary::Access::wordCount(result) ? boundary::Access::words(result)[w + 1].firstReading
                                                               : boundary::Access::readingCount(result);
  return {boundary::Access::readings(result) + first, end - first};
}

// INFO: Every reading of every word, in order.
[[nodiscard]] inline std::span<const Reading> readings(const Result& result) noexcept {
  return {boundary::Access::readings(result), boundary::Access::readingCount(result)};
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::size_t readingCount(const Result& result, WordId word) noexcept {
  return readings(result, word).size();
}

// INFO: Reading `readingIndex` of the word, decoded.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) ReadingDetail detail(const Result& result, WordId word,
                                                                        std::size_t readingIndex) noexcept;

// INFO: The whole result as a table of Rows, in order.
WHITAKER_TAG(bind) [[nodiscard]] inline auto rows(const Result& result) noexcept {
  return std::views::iota(std::size_t{0}, wordCount(result)) | std::views::transform([&result](std::size_t w) {
           const WordId word{w};
           const auto all = readings(result, word);
           return std::views::iota(std::size_t{0}, std::max<std::size_t>(all.size(), 1)) |
                  std::views::transform(
                      [word, all, text = spelling(result, word), cut = trimmed(result, word)](std::size_t r) {
                        return Row{word, text, cut, r < all.size() ? std::optional{all[r]} : std::nullopt};
                      });
         }) |
         std::views::join;
}

[[nodiscard]] WHITAKER_TAG(api) unsigned imageFormat() noexcept;
[[nodiscard]] WHITAKER_TAG(api) const char* imageChecksum() noexcept;

WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) const char* addonSpelling(std::uint16_t id) noexcept;
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) const char* addonMeaning(std::uint16_t id) noexcept;

WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) DictionaryWordStems stems(DictionaryWordId id) noexcept;

// INFO: The reading's dictionary form, empty for a Roman numeral or when WORDS gives none.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) DictionaryForm dictionaryForm(const Result& result, WordId word,
                                                                                 std::size_t readingIndex) noexcept;

// INFO: Zeroed for rule 0, which is none.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) SpellingRule spellingRule(std::uint8_t rule) noexcept;

// INFO: A reading's place among all the sentence's readings, word after word.
enum class Cell : std::uint16_t {};

// INFO: The app names its values, and the library never reads them.
enum class LinkKind : std::uint16_t {};

struct Link {
  Cell first{};
  Cell second{};
  LinkKind kind{};
  bool possible{};
};
static_assert(std::is_trivially_copyable_v<Link>);

inline constexpr std::size_t kMaxSentenceReadings =
    std::size_t{std::numeric_limits<std::underlying_type_t<Cell>>::max()} + 1;

// INFO: A Result with a flag on each reading and links between them. It allocates on first use.
// NOTE: addWord and setLink may move the arrays, and removeLink reorders the links. A Cell lasts until clear().
class Sentence {
public:
  Sentence() noexcept = default;
  WHITAKER_TAG(api) ~Sentence();
  Sentence(Sentence&& other) noexcept;
  Sentence& operator=(Sentence&& other) noexcept;

  struct Storage;

private:
  Result result{};
  bool* disabled = nullptr;
  Link* links = nullptr;
  std::size_t linkCount = 0;
  Storage* storage = nullptr;

  friend struct boundary::Access;

  friend void swap(Sentence& a, Sentence& b) noexcept {
    swap(a.result, b.result);
    std::swap(a.disabled, b.disabled);
    std::swap(a.links, b.links);
    std::swap(a.linkCount, b.linkCount);
    std::swap(a.storage, b.storage);
  }
};

inline Sentence::Sentence(Sentence&& other) noexcept { swap(*this, other); }

inline Sentence& Sentence::operator=(Sentence&& other) noexcept {
  swap(*this, other);
  return *this;
}

static_assert(!std::is_copy_constructible_v<Sentence>);

// NOTE: The library never checks whether a reading or a link is right.

// INFO: InvalidArgument for a spelling with whitespace or a marks that is no Marks. InputTooLong for one past
//  kMaxWordLength (after folding, when folded) or for more than kMaxSentenceReadings readings. On an error the
//  sentence is unchanged.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) Status addWord(Sentence& sentence, std::string_view spelling,
                                                                  Marks marks = Marks::kept) noexcept;
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) Status disableReading(Sentence& sentence, Cell reading) noexcept;
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) Status enableReading(Sentence& sentence, Cell reading) noexcept;
// INFO: Adds the link, or sets its possible when first, second and kind are already linked.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) Status setLink(Sentence& sentence, Cell first, Cell second,
                                                                  LinkKind kind, bool possible) noexcept;
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) Status removeLink(Sentence& sentence, Cell first, Cell second,
                                                                     LinkKind kind) noexcept;
WHITAKER_TAG(bind) WHITAKER_TAG(api) void clear(Sentence& sentence) noexcept;
[[nodiscard]] WHITAKER_TAG(api) Status clone(const Sentence& sentence, Sentence& copy) noexcept;

// INFO: The sentence's words and readings, for every call that reads a Result.
[[nodiscard]] inline const Result& result(const Sentence& sentence) noexcept {
  return boundary::Access::result(sentence);
}

// INFO: The sentence's words, read as Result's calls read them.
WHITAKER_TAG(bind) [[nodiscard]] inline std::size_t wordCount(const Sentence& sentence) noexcept {
  return wordCount(result(sentence));
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::string_view spelling(const Sentence& sentence, WordId word) noexcept {
  return spelling(result(sentence), word);
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::size_t readingCount(const Sentence& sentence, WordId word) noexcept {
  return readingCount(result(sentence), word);
}

WHITAKER_TAG(bind) [[nodiscard]] inline ReadingDetail detail(const Sentence& sentence, WordId word,
                                                             std::size_t readingIndex) noexcept {
  return detail(result(sentence), word, readingIndex);
}

WHITAKER_TAG(bind) [[nodiscard]] inline DictionaryForm dictionaryForm(const Sentence& sentence, WordId word,
                                                                      std::size_t readingIndex) noexcept {
  return dictionaryForm(result(sentence), word, readingIndex);
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::span<const Link> links(const Sentence& sentence) noexcept {
  return {boundary::Access::links(sentence), boundary::Access::linkCount(sentence)};
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::size_t linkCount(const Sentence& sentence) noexcept {
  return links(sentence).size();
}

// INFO: Empty past the end.
WHITAKER_TAG(bind) [[nodiscard]] inline Link link(const Sentence& sentence, std::size_t index) noexcept {
  return index < linkCount(sentence) ? links(sentence)[index] : Link{};
}

WHITAKER_TAG(bind) [[nodiscard]] inline bool disabled(const Sentence& sentence, const Cell reading) noexcept {
  const auto r = std::to_underlying(reading);
  return r < readings(result(sentence)).size() && boundary::Access::disabled(sentence)[r];
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::optional<Cell> cell(const Sentence& sentence, const WordId word,
                                                                 const std::size_t reading) noexcept {
  const auto all = readings(result(sentence), word);
  if (reading >= all.size())
    return std::nullopt;
  return Cell(static_cast<std::size_t>(all.data() - readings(result(sentence)).data()) + reading);
}

} // namespace whitaker

#undef WHITAKER_TAG
#undef WHITAKER_TAG_api
#undef WHITAKER_TAG_bind
#undef WHITAKER_TAG_hide
