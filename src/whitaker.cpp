#include <whitaker.hpp>
#include "image_checksum.h"
#include "marks.hpp"
#include "parse/adverb.hpp"
#include "parse/find_readings.hpp"
#include "parse/respellings.hpp"
#include "parse/result.hpp"
#include "per_thread.hpp"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <new>
#include <limits>
#include <expected>
#include <type_traits>

namespace whitaker {
namespace {
using namespace parse;
using boundary::Access;
[[nodiscard, gnu::always_inline]] inline Work& work() { return PerThread<Work>::get(); }

// TODO: A real test for a name. This only checks for a capital then a small letter, as a quick way out.
[[nodiscard]] bool looksLikeAName(const std::string_view word) {
  return word.size() > 1 && word[0] >= 'A' && word[0] <= 'Z' && word[1] >= 'a' && word[1] <= 'z';
}
[[nodiscard]] bool readWord(const std::string_view word) {
  work().count = 0;
  work().changeCount = 0;
  work().trimmed = 0;
  work().outOfMemory = false;
  work().word = word;
  WHITAKER_TRACE_HOOK(begin());
  if (word.empty())
    return true;
  findReadings(work(), word);
  if (!foundOrTrimmed(work()) && !looksLikeAName(word) && !addRespelledReadings(work(), word))
    addRespelledEncliticReadings(work(), word);
  WHITAKER_TRACE_HOOK(respelled(work()));
  addAdverbsOfAdjectives(work());
  WHITAKER_TRACE_HOOK(ran(whitaker::trace::Pass::adverbs, work()));
  WHITAKER_TRACE_HOOK(end(work()));
  return !work().outOfMemory;
}

// INFO: Room for `more` items after the `used` ones.
template <typename T>
[[nodiscard]] bool reserve(T*& items, std::size_t& capacity, const std::size_t used, const std::size_t more) {
  constexpr auto maximum = std::numeric_limits<std::size_t>::max() / sizeof(T);
  if (more > maximum - used)
    return false;
  const auto needed = used + more;
  if (needed <= capacity)
    return true;
  std::size_t grown = capacity ? capacity : std::min(std::size_t{16}, maximum);
  while (grown < needed)
    grown = grown > maximum / 2 ? maximum : grown * 2;
  auto* const moved = static_cast<T*>(std::realloc(items, grown * sizeof(T)));
  if (!moved)
    return false;
  items = moved;
  capacity = grown;
  return true;
}
} // namespace

struct Result::Storage {
  std::size_t wordCapacity{}, readingCapacity{}, dataCapacity{}, dataBytes{};
};
static_assert(std::is_trivially_copyable_v<Result::Storage>);

namespace {

[[nodiscard]] bool makeStorage(auto& owner) {
  using Storage = std::remove_cvref_t<decltype(owner)>::Storage;
  if (!Access::storage(owner))
    Access::storage(owner) = new (std::nothrow) Storage{};
  return Access::storage(owner) != nullptr;
}

// INFO: The changes the word's readings use, numbered from 1 in the order they are first used, and the bytes its
//  data takes.
struct WordData {
  unsigned char remap[256]{};
  unsigned used{};
  std::size_t bytes{};
};

// NOTE: An encoded change takes at most sizeof(Change) bytes.
[[nodiscard]] WordData measure(const std::size_t size) {
  WordData word{};
  unsigned char encoded[sizeof(Change)];
  for (int i = 0; i < work().count; ++i) {
    const unsigned n = work().matches[i].changes;
    if (n && !word.remap[n]) {
      word.remap[n] = static_cast<unsigned char>(++word.used);
      word.bytes += encodeChange(work().changes[n - 1], encoded);
    }
  }
  word.bytes += word.used * 2 + size + 2;
  return word;
}

// INFO: The word's spelling, its changes' offsets and changes, and its readings, after what the result holds.
void write(Result& result, const WordData& word, const char* const spelling, const std::size_t size) {
  auto& s = *Access::storage(result);
  auto* const data = Access::data(result) + s.dataBytes;
  data[0] = static_cast<unsigned char>(size | (work().trimmed ? boundary::kTrimmedFlag : 0u));
  std::copy_n(spelling, size, data + 1);
  data[size + 1] = 0;
  auto* const pool = data + size + 2;
  static_assert((kMaximumChanges + 1) * (2 + sizeof(Change)) <= 0x10000);
  unsigned offset = word.used * 2;
  for (unsigned n = 1; n <= work().changeCount; ++n)
    if (word.remap[n]) {
      const unsigned at = unsigned(word.remap[n] - 1) * 2;
      pool[at] = static_cast<unsigned char>(offset);
      pool[at + 1] = static_cast<unsigned char>(offset >> 8);
      offset += encodeChange(work().changes[n - 1], pool + offset);
    }
  const auto count = static_cast<std::size_t>(work().count);
  auto* const readings = Access::readings(result) + Access::readingCount(result);
  for (std::size_t i = 0; i < count; ++i) {
    readings[i] = work().matches[i];
    readings[i].changes = word.remap[readings[i].changes];
  }
  Access::words(result)[Access::wordCount(result)++] = {.firstReading = Access::readingCount(result),
                                                        .firstData = s.dataBytes};
  Access::readingCount(result) += count;
  s.dataBytes += word.bytes;
}

[[nodiscard]] bool appendWord(Result& result, const char* const spelling, const std::size_t size) {
  const auto word = measure(size);
  auto& s = *Access::storage(result);
  if (!reserve(Access::words(result), s.wordCapacity, Access::wordCount(result), 1) ||
      !reserve(Access::readings(result), s.readingCapacity, Access::readingCount(result),
               static_cast<std::size_t>(work().count)) ||
      !reserve(Access::data(result), s.dataCapacity, s.dataBytes, word.bytes))
    return false;
  write(result, word, spelling, size);
  return true;
}

// INFO: A word as the library reads it, copied into `copy`: as written, or with its marks folded. Its size, or the
//  status saying why there is none.
[[nodiscard]] std::expected<std::size_t, Status> spell(const std::string_view written, const Marks marks,
                                                       char (&copy)[kMaxWordLength]) {
  if (marks != Marks::kept && marks != Marks::folded)
    return std::unexpected{Status::invalidArgument};
  if (marks == Marks::folded) {
    if (const auto size = whitaker::marks::fold(written, copy))
      return *size;
    return std::unexpected{Status::inputTooLong};
  }
  if (written.size() > kMaxWordLength)
    return std::unexpected{Status::inputTooLong};
  std::ranges::copy(written, copy);
  return written.size();
}

[[nodiscard]] std::expected<std::size_t, Status> start(Result& result, const char* const word, const std::size_t size,
                                                       const bool replace, const Marks marks,
                                                       char (&copy)[kMaxWordLength]) {
  if (!word && size)
    return std::unexpected{Status::invalidArgument};
  const auto spelled = spell({word, size}, marks, copy);
  if (!spelled)
    return spelled;
  if (replace)
    clear(result);
  if (!makeStorage(result))
    return std::unexpected{Status::outOfMemory};
  return spelled;
}

} // namespace

Status boundary::read(Result& result, const char* const word, const std::size_t size, const bool replace,
                      const Marks marks) noexcept {
  char copy[kMaxWordLength]{};
  const auto spelled = start(result, word, size, replace, marks, copy);
  if (!spelled)
    return spelled.error();
  return readWord({copy, *spelled}) && appendWord(result, copy, *spelled) ? Status::ok : Status::outOfMemory;
}

Status boundary::readTrimmed(Result& result, const char* const word, const std::size_t size,
                             const Marks marks) noexcept {
  char copy[kMaxWordLength]{};
  const auto spelled = start(result, word, size, true, marks, copy);
  if (!spelled)
    return spelled.error();
  if (!readWord({copy, *spelled}))
    return Status::outOfMemory;
  if (work().trimmed)
    addTrimmedReadings(work(), work().word);
  else
    work().count = 0;
  work().trimmed = 0;
  return !work().outOfMemory && appendWord(result, copy, *spelled) ? Status::ok : Status::outOfMemory;
}

bool boundary::cloneInto(const Result& result, Result& copy) noexcept {
  if (!Access::wordCount(result))
    return true;
  if (!makeStorage(copy))
    return false;
  auto& s = *Access::storage(copy);
  if (!reserve(Access::words(copy), s.wordCapacity, 0, Access::wordCount(result)) ||
      !reserve(Access::readings(copy), s.readingCapacity, 0, Access::readingCount(result)) ||
      !reserve(Access::data(copy), s.dataCapacity, 0, Access::storage(result)->dataBytes))
    return false;
  std::copy_n(Access::words(result), Access::wordCount(result), Access::words(copy));
  std::copy_n(Access::readings(result), Access::readingCount(result), Access::readings(copy));
  std::copy_n(Access::data(result), Access::storage(result)->dataBytes, Access::data(copy));
  Access::wordCount(copy) = Access::wordCount(result);
  Access::readingCount(copy) = Access::readingCount(result);
  s.dataBytes = Access::storage(result)->dataBytes;
  return true;
}

Result::~Result() {
  std::free(words);
  std::free(readings);
  std::free(data);
  delete storage;
}

void clear(Result& result) noexcept {
  Access::wordCount(result) = Access::readingCount(result) = 0;
  if (Access::storage(result))
    Access::storage(result)->dataBytes = 0;
}

ReadingDetail detail(const Result& result, const WordId word, const std::size_t readingIndex) noexcept {
  ReadingDetail out{};
  const auto all = readings(result, word);
  if (readingIndex >= all.size())
    return out;
  const Reading& r = all[readingIndex];
  const auto text = spelling(result, word);
  Change c{};
  if (r.changes) {
    const auto* const pool =
        Access::data(result) + Access::words(result)[std::to_underlying(word)].firstData + text.size() + 2;
    const unsigned at = unsigned(r.changes - 1) * 2;
    c = decodeChange(pool + (pool[at] | unsigned(pool[at + 1]) << 8));
  }
  parse::decode(text, r, c, out);
  return out;
}

unsigned imageFormat() noexcept { return rel::kVersion; }
const char* imageChecksum() noexcept { return WHITAKER_IMAGE_SHA256; }
const char* addonSpelling(const std::uint16_t id) noexcept { return addons::addonSpelling(id); }
const char* addonMeaning(const std::uint16_t id) noexcept { return addons::addonMeaning(id); }
DictionaryWordStems stems(const DictionaryWordId id) noexcept { return rel::stems(std::to_underlying(id)); }
DictionaryForm dictionaryForm(const Result& result, const WordId word, const std::size_t readingIndex) noexcept {
  const auto all = readings(result, word);
  if (readingIndex >= all.size())
    return {};
  const auto& r = all[readingIndex];
  const auto governedCase = r.part == latin::Part::preposition ? parse::grammar(r).caseOf : latin::Case{};
  return rel::dictionaryForm(r.entry, governedCase);
}
SpellingRule spellingRule(const std::uint8_t rule) noexcept { return parse::spellingRule(rule); }

struct Sentence::Storage {
  std::size_t disabledCapacity{}, linkCapacity{};
};

namespace {

[[nodiscard]] bool holds(const Sentence& sentence, const Cell reading) {
  return std::to_underlying(reading) < readings(result(sentence)).size();
}

[[nodiscard]] Status setDisabled(Sentence& sentence, const Cell reading, const bool value) {
  if (!holds(sentence, reading))
    return Status::invalidArgument;
  Access::disabled(sentence)[std::to_underlying(reading)] = value;
  return Status::ok;
}

[[nodiscard]] Link* findLink(Sentence& sentence, const Cell first, const Cell second, const LinkKind kind) {
  for (auto& link : std::span{Access::links(sentence), Access::linkCount(sentence)})
    if (link.first == first && link.second == second && link.kind == kind)
      return &link;
  return nullptr;
}

} // namespace

Sentence::~Sentence() {
  std::free(disabled);
  std::free(links);
  delete storage;
}

Status addWord(Sentence& sentence, const std::string_view spelling, const Marks marks) noexcept {
  if (spelling.find_first_of(" \t\n\v\f\r") != std::string_view::npos)
    return Status::invalidArgument;
  char copy[kMaxWordLength]{};
  const auto spelled = spell(spelling, marks, copy);
  if (!spelled)
    return spelled.error();
  auto& words = Access::result(sentence);
  if (!makeStorage(words) || !makeStorage(sentence) || !readWord({copy, *spelled}))
    return Status::outOfMemory;
  const auto before = readings(words).size();
  const auto count = static_cast<std::size_t>(work().count);
  if (count > kMaxSentenceReadings - before)
    return Status::inputTooLong;
  if (!reserve(Access::disabled(sentence), Access::storage(sentence)->disabledCapacity, before, count) ||
      !appendWord(words, copy, *spelled))
    return Status::outOfMemory;
  std::fill_n(Access::disabled(sentence) + before, count, false);
  return Status::ok;
}

Status disableReading(Sentence& sentence, const Cell reading) noexcept { return setDisabled(sentence, reading, true); }

Status enableReading(Sentence& sentence, const Cell reading) noexcept { return setDisabled(sentence, reading, false); }

Status setLink(Sentence& sentence, const Cell first, const Cell second, const LinkKind kind,
               const bool possible) noexcept {
  if (!holds(sentence, first) || !holds(sentence, second))
    return Status::invalidArgument;
  if (auto* const link = findLink(sentence, first, second, kind)) {
    link->possible = possible;
    return Status::ok;
  }
  auto& count = Access::linkCount(sentence);
  assert(Access::storage(sentence));
  if (!reserve(Access::links(sentence), Access::storage(sentence)->linkCapacity, count, 1))
    return Status::outOfMemory;
  Access::links(sentence)[count++] = {first, second, kind, possible};
  return Status::ok;
}

Status removeLink(Sentence& sentence, const Cell first, const Cell second, const LinkKind kind) noexcept {
  auto* const link = findLink(sentence, first, second, kind);
  if (!link)
    return Status::invalidArgument;
  *link = Access::links(sentence)[--Access::linkCount(sentence)];
  return Status::ok;
}

void clear(Sentence& sentence) noexcept {
  clear(Access::result(sentence));
  Access::linkCount(sentence) = 0;
}

Status clone(const Sentence& sentence, Sentence& copy) noexcept {
  Sentence fresh;
  const auto count = readings(result(sentence)).size();
  const auto linkCount = Access::linkCount(sentence);
  if (!boundary::cloneInto(result(sentence), Access::result(fresh)) || !makeStorage(fresh) ||
      !reserve(Access::disabled(fresh), Access::storage(fresh)->disabledCapacity, 0, count) ||
      !reserve(Access::links(fresh), Access::storage(fresh)->linkCapacity, 0, linkCount))
    return Status::outOfMemory;
  std::copy_n(Access::disabled(sentence), count, Access::disabled(fresh));
  std::copy_n(Access::links(sentence), linkCount, Access::links(fresh));
  Access::linkCount(fresh) = linkCount;
  copy = std::move(fresh);
  return Status::ok;
}
} // namespace whitaker
