#include "parse/stored_change.hpp"
#include "search/image.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace whitaker {
namespace {
namespace rel = whitaker::relationship;

// INFO: The stem's length, and above it its pattern: which letters to put back, as v for u. Most have none. Read by
//  itself, as nothing else in the dictionary's entry is needed.
[[nodiscard]] unsigned stemCode(const Reading& r) {
  static_assert([] {
    const rel::DictionaryRecord record{};
    return &std::get<0>(record.fields()) == &record.stems;
  }());
  const auto* const stems = rel::imageRecord(rel::Section::Dictionaries, r.entry);
  return rel::readField<std::uint16_t>(stems + sizeof(std::uint16_t) * (r.stem & 3));
}

void add(WordPieces& out, const std::size_t size, const PieceKind kind, const std::uint16_t addon = kNoAddon) {
  if (size == 0)
    return;
  const Piece last = out.pieceCount == 0 ? Piece{} : out.pieces[out.pieceCount - 1];
  out.pieces[out.pieceCount++] = {
      .addon = addon,
      .begin = static_cast<std::uint8_t>(last.begin + last.size),
      .size = static_cast<std::uint8_t>(size),
      .kind = kind,
  };
}

void putBack(char* const letters, const std::size_t stem, const unsigned pattern) {
  const char* const from = rel::imageStrings() + rel::read32(rel::imageRecord(rel::Section::StemPatterns, pattern));
  for (std::size_t i = 0; i < stem; ++i)
    if (from[i] != '.')
      letters[i] = from[i];
}

// INFO: For a reading without a change, which is most of them.
[[nodiscard]] WordPieces plainPieces(const std::string_view word, const Reading& r) {
  assert(r.stem >> 2 == 0);
  const unsigned code = stemCode(r);
  const unsigned stem = code & ((1u << rel::kStemLengthBits) - 1);
  const unsigned pattern = code >> rel::kStemLengthBits;

  WordPieces out{};
  for (std::size_t i = 0; i < word.size(); ++i)
    out.text[i] = facts::foldLetter(word[i]);

  if (pattern != 0) [[unlikely]]
    putBack(out.text, stem, pattern);

  add(out, stem, PieceKind::stem);
  add(out, word.size() - stem, PieceKind::ending);
  return out;
}

// INFO: What the pieces need of a change. The pointers go to the bytes in the Result.
struct ChangedSpelling {
  const unsigned char* addons{};
  std::uint8_t addonCount{};

  std::uint8_t stemLength = 255, endingLength = 255;

  const unsigned char* stemText{};
  const unsigned char* endingText{};
  std::uint8_t stemTextLength{}, endingTextLength{};
};
static_assert(std::is_trivially_copyable_v<ChangedSpelling>);

static_assert(std::to_underlying(PieceKind::tickon) == std::to_underlying(latin::AddonKind::tickon) &&
              std::to_underlying(PieceKind::prefix) == std::to_underlying(latin::AddonKind::prefix) &&
              std::to_underlying(PieceKind::suffix) == std::to_underlying(latin::AddonKind::suffix) &&
              std::to_underlying(PieceKind::tackon) == std::to_underlying(latin::AddonKind::tackon) &&
              std::to_underlying(PieceKind::packon) == std::to_underlying(latin::AddonKind::packon));

// INFO: A Roman numeral is all stem.
[[nodiscard]] std::size_t writeStem(char* const at, const std::string_view typed, const Reading& r,
                                    const ChangedSpelling& changed, const bool isAsTyped) {
  if (r.entry == std::to_underlying(kNoDictionaryWord)) {
    std::ranges::copy(typed, at);
    return typed.size();
  }

  const unsigned code = stemCode(r);
  const std::size_t stem = changed.stemLength != 255 ? changed.stemLength : code & ((1u << rel::kStemLengthBits) - 1);

  if (changed.stemTextLength != 0)
    std::copy_n(changed.stemText, stem, at);
  else if (isAsTyped)
    std::copy_n(typed.data(), stem, at);
  else {
    std::transform(typed.data(), typed.data() + stem, at, facts::foldLetter);
    if (const unsigned pattern = code >> rel::kStemLengthBits; pattern != 0)
      putBack(at, stem, pattern);
  }
  return stem;
}

// NOTE: Kept out of pieces(), as with this in it every plain reading takes longer.
[[nodiscard, gnu::noinline]] WordPieces changedPieces(const std::string_view word, const Reading& r,
                                                      const unsigned char* change) {
  using latin::AddonKind;
  const unsigned flags = change[0] | unsigned(change[1]) << 8;
  change += 2;
  ChangedSpelling changed{};
  parse::layout(change, changed, flags);

  WordPieces out{};
  char* at = out.text;
  const auto idAt = [&](const unsigned i) {
    return static_cast<std::uint16_t>(changed.addons[2 * i] | unsigned(changed.addons[2 * i + 1]) << 8);
  };
  const auto addAddon = [&](const std::uint16_t id) {
    const auto& addon = addons::addon(id);
    at = std::ranges::copy(addons::spelling(addon), at).out;
    add(out, addon.fixLength, PieceKind{std::to_underlying(addon.kind)}, id);
  };

  bool isAsTyped = false;
  std::size_t suffix = 0;
  std::uint16_t suffixId = kNoAddon;
  for (unsigned i = 0; i < changed.addonCount; ++i) {
    const std::uint16_t id = idAt(i);
    const auto& addon = addons::addon(id);
    isAsTyped = isAsTyped || addon.kind == AddonKind::prefix || addon.kind == AddonKind::suffix ||
                addon.kind == AddonKind::packon;
    if (addon.kind == AddonKind::tickon || addon.kind == AddonKind::prefix)
      addAddon(id);
    else if (addon.kind == AddonKind::suffix) {
      suffix = addon.fixLength;
      suffixId = id;
    }
  }

  const std::string_view typed = word.substr(r.stem >> 2);
  const std::size_t stem = writeStem(at, typed, r, changed, isAsTyped);
  at += stem;
  // INFO: The library keeps a suffix as the end of the stem.
  add(out, stem - suffix, PieceKind::stem);
  add(out, suffix, PieceKind::suffix, suffixId);

  std::size_t ending = changed.endingTextLength;
  if (ending != 0)
    std::copy_n(changed.endingText, ending, at);
  else {
    ending = changed.endingLength != 255 ? changed.endingLength : typed.size() - stem;
    std::transform(typed.data() + stem, typed.data() + stem + ending, at, facts::foldLetter);
  }
  at += ending;
  add(out, ending, PieceKind::ending);

  // INFO: The last one attached was found first.
  for (unsigned i = changed.addonCount; i-- > 0;)
    if (const auto kind = addons::addon(idAt(i)).kind; kind == AddonKind::tackon || kind == AddonKind::packon)
      addAddon(idAt(i));
  return out;
}

} // namespace

WordPieces pieces(const Result& result, const WordIndex word, const std::size_t readingIndex) noexcept {
  const auto all = readings(result, word);
  if (readingIndex >= all.size())
    return {};
  const Reading& r = all[readingIndex];
  const auto text = spelling(result, word);
  return r.changes ? changedPieces(text, r, parse::storedChange(result, word, r)) : plainPieces(text, r);
}

} // namespace whitaker
