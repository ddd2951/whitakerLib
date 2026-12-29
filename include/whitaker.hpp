#pragma once
#include <dictionary_form_capacity.hpp>
#include <latin_generated.hpp>
#include <word_source_config.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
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

// INFO: The tags gen reads to write the bindings: bind for every language, and bindC for only C. Python and JavaScript
//  look up one word at a time, so the calls for many words are only bound for C.
// NOTE: Without reflection the binding tags are empty, so this header stays C++23.
#ifdef __cpp_impl_reflection
namespace whitaker::tag {
struct Bind {};
struct BindC {};
struct Hide {};
inline constexpr Bind bind;
inline constexpr BindC bindC;
inline constexpr Hide hide;
} // namespace whitaker::tag
#define WHITAKER_TAG_bind [[= ::whitaker::tag::bind]]
#define WHITAKER_TAG_bindC [[= ::whitaker::tag::bindC]]
#define WHITAKER_TAG_hide [[= ::whitaker::tag::hide]]
#else
#define WHITAKER_TAG_bind
#define WHITAKER_TAG_bindC
#define WHITAKER_TAG_hide
#endif

namespace whitaker {

inline constexpr char kVersion[] = "0.4.4";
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

enum class WordIndex : std::size_t {};

struct WordOffsets {
  std::size_t firstReading{};
  std::size_t firstData{};
};

static_assert(std::is_trivially_copyable_v<WordOffsets>);

// INFO: One reading, packed; detail() unpacks it.
using Reading = latin::packed::Reading;
static_assert(sizeof(Reading) == 8);
static_assert(std::is_trivially_copyable_v<Reading>);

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

// INFO: The library's own way into the arrays and counts of a Result. A const one gives them read-only.
struct boundary::Access {
  static auto& words(auto& result) noexcept { return result.words; }
  static auto& readings(auto& result) noexcept { return result.readings; }
  static auto& data(auto& result) noexcept { return result.data; }
  static auto& wordCount(auto& result) noexcept { return result.wordCount; }
  static auto& readingCount(auto& result) noexcept { return result.readingCount; }
  static auto& storage(auto& owner) noexcept { return owner.storage; }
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

WHITAKER_TAG(bindC) [[nodiscard]] inline Status append(Result& result, std::string_view word,
                                                       Marks marks = Marks::kept) noexcept {
  return boundary::read(result, word.data(), word.size(), false, marks);
}

// INFO: As analyze, with only the readings WORDS' trim left out: the rare and archaic endings beside common ones
//  (virum as "of men"). None when isTrimmed(result, word) after analyze would be false.
WHITAKER_TAG(bind) [[nodiscard]] inline Status analyzeTrimmed(Result& result, std::string_view word,
                                                              Marks marks = Marks::kept) noexcept {
  return boundary::readTrimmed(result, word.data(), word.size(), marks);
}

WHITAKER_TAG(bindC) [[nodiscard]] inline std::size_t wordCount(const Result& result) noexcept {
  return boundary::Access::wordCount(result);
}

// INFO: The word as it was given, NUL-terminated.
WHITAKER_TAG(bindC) [[nodiscard]] inline std::string_view spelling(const Result& result, WordIndex word) noexcept {
  const auto w = std::to_underlying(word);
  if (w >= boundary::Access::wordCount(result))
    return {};
  const auto* data = boundary::Access::data(result) + boundary::Access::words(result)[w].firstData;
  return {reinterpret_cast<const char*>(data + 1), std::size_t(*data & boundary::kSpellingSizeMask)};
}

[[nodiscard]] inline std::span<const Reading> readings(const Result& result, WordIndex word) noexcept {
  const auto w = std::to_underlying(word);
  if (w >= boundary::Access::wordCount(result))
    return {};
  const auto first = boundary::Access::words(result)[w].firstReading;
  const auto end = w + 1 < boundary::Access::wordCount(result) ? boundary::Access::words(result)[w + 1].firstReading
                                                               : boundary::Access::readingCount(result);
  return {boundary::Access::readings(result) + first, end - first};
}

[[nodiscard]] inline std::span<const Reading> readings(const Result& result) noexcept {
  return {boundary::Access::readings(result), boundary::Access::readingCount(result)};
}

WHITAKER_TAG(bind) [[nodiscard]] inline std::size_t readingCount(const Result& result, WordIndex word) noexcept {
  return readings(result, word).size();
}

// INFO: Whether rarer readings of the word were left out, as WORDS does.
WHITAKER_TAG(bind) [[nodiscard]] inline bool isTrimmed(const Result& result, WordIndex word) noexcept {
  const auto w = std::to_underlying(word);
  return w < boundary::Access::wordCount(result) &&
         (boundary::Access::data(result)[boundary::Access::words(result)[w].firstData] & boundary::kTrimmedFlag) != 0;
}

// INFO: One row of a batch: one per reading, or one with no reading for a word that has none.
struct Row {
  WordIndex word{};
  std::string_view spelling{};
  bool isTrimmed{};
  std::optional<Reading> reading{};
};
static_assert(std::is_trivially_copyable_v<Row>);

[[nodiscard]] inline auto rows(const Result& result) noexcept {
  return std::views::iota(std::size_t{0}, wordCount(result)) | std::views::transform([&result](std::size_t w) {
           const WordIndex word{w};
           const auto all = readings(result, word);
           return std::views::iota(std::size_t{0}, std::max<std::size_t>(all.size(), 1)) |
                  std::views::transform(
                      [word, all, text = spelling(result, word), cut = isTrimmed(result, word)](std::size_t r) {
                        return Row{word, text, cut, r < all.size() ? std::optional{all[r]} : std::nullopt};
                      });
         }) |
         std::views::join;
}

// INFO: DICTLINE's words first, then UNIQUES', from kFirstUnique.
enum class DictionaryWordId : std::uint16_t {};
inline constexpr DictionaryWordId kFirstUnique{word_source::kDictlineEntries + 1};
inline constexpr DictionaryWordId kNoDictionaryWord{0xFFFF};

inline constexpr std::uint16_t kNoAddon = 0xFFFF;

struct AddonStep {
  std::uint16_t id{};
  latin::AddonKind kind{};
};
static_assert(std::is_trivially_copyable_v<AddonStep>);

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

WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) ReadingDetail detail(const Result& result, WordIndex word,
                                                                        std::size_t readingIndex) noexcept;

// INFO: WORDS' dictionary form, including its grammar labels, NUL-terminated.
struct DictionaryForm {
  char text[kMaxDictionaryFormLength + 1]{};
};
static_assert(std::is_trivially_copyable_v<DictionaryForm>);

// INFO: The reading's dictionary form, empty for a Roman numeral or when WORDS gives none.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) DictionaryForm dictionaryForm(const Result& result, WordIndex word,
                                                                                 std::size_t readingIndex) noexcept;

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

WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) DictionaryWordStems stems(DictionaryWordId id) noexcept;

enum class PieceKind : std::uint8_t {
  tickon,
  prefix,
  suffix,
  tackon,
  packon,
  stem,
  ending,
};

// INFO: A stem and an ending have kNoAddon.
struct Piece {
  std::uint16_t addon{};
  std::uint8_t begin{};
  std::uint8_t size{};
  PieceKind kind{};
};
static_assert(std::is_trivially_copyable_v<Piece>);

// INFO: The word a reading was found by, taken apart, as vir, um and que. That word and what was attached to it are at
//  most kMaxWordLength letters each.
struct WordPieces {
  char text[2 * kMaxWordLength]{};
  Piece pieces[kMaxWordLength / 2 + 2]{};
  std::uint8_t pieceCount{};
};
static_assert(std::is_trivially_copyable_v<WordPieces>);
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) WordPieces pieces(const Result& result, WordIndex word,
                                                                     std::size_t readingIndex) noexcept;

WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) const char* addonSpelling(std::uint16_t id) noexcept;
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) const char* addonMeaning(std::uint16_t id) noexcept;

struct SpellingRule {
  const char* first{};
  const char* second{};
  bool reversed{};
  bool slur{};
  latin::SpellingKind kind{};
};
static_assert(std::is_trivially_copyable_v<SpellingRule>);

// INFO: Zeroed for rule 0, which is none.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) SpellingRule spellingRule(std::uint8_t rule) noexcept;

WHITAKER_TAG(bindC) WHITAKER_TAG(api) void clear(Result& result) noexcept;

[[nodiscard]] inline std::optional<Result> clone(const Result& result) noexcept {
  Result copy;
  return boundary::cloneInto(result, copy) ? std::optional<Result>{std::move(copy)} : std::nullopt;
}

WHITAKER_TAG(bindC) [[nodiscard]] WHITAKER_TAG(api) unsigned imageFormat() noexcept;
WHITAKER_TAG(bindC) [[nodiscard]] WHITAKER_TAG(api) const char* imageChecksum() noexcept;

// INFO: Who made the dictionary, where it comes from, and its licence in the maker's own words.
WHITAKER_TAG(bind) [[nodiscard]] WHITAKER_TAG(api) const char* imageLicence() noexcept;

} // namespace whitaker

#undef WHITAKER_TAG
#undef WHITAKER_TAG_api
#undef WHITAKER_TAG_bind
#undef WHITAKER_TAG_bindC
#undef WHITAKER_TAG_hide
