#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace Sager {

struct CodePoint {
  std::uint32_t value{};
  std::size_t size{};
};

// NOTE: The bytes after the first are not checked.
constexpr CodePoint codePointAt(const std::string_view text, const std::size_t at) {
  const auto lead = std::uint8_t(text[at]);
  if (lead < 0x80)
    return {.value = lead, .size = 1};

  const auto size = std::size_t(std::countl_one(lead));
  if (size == 1 || size > 4 || at + size > text.size())
    return {.value = 0xfffd, .size = 1};

  std::uint32_t value = lead & (0xffu >> size);
  for (std::size_t next = 1; next < size; ++next)
    value = value << 6 | (std::uint8_t(text[at + next]) & 0x3f);
  return {.value = value, .size = size};
}

static_assert(codePointAt("\u014d", 0).value == 0x14d && codePointAt("\u014d", 0).size == 2);

struct Range {
  std::uint32_t first{};
  std::uint32_t last{};
};

constexpr bool isInOneOf(const std::span<const Range> ranges, const std::uint32_t point) {
  return std::ranges::any_of(ranges, [&](const Range& each) { return point >= each.first && point <= each.last; });
}

// TODO: Greek, the last three, only counts as letters. Nothing smart is done with it yet.
inline constexpr auto kLetters = std::to_array<Range>({
    {U'A', U'Z'},
    {U'a', U'z'},
    {U'À', U'Ö'},
    {U'Ø', U'ö'},
    {U'ø', U'ɏ'},
    {U'Ḁ', U'ỿ'},
    {U'ﬀ', U'ﬆ'},
    {U'Ά', U'Ά'},
    {U'Έ', U'Ͽ'},
    {U'ἀ', U'ῼ'},
});

inline constexpr auto kCommonMarks =
    std::to_array<Range>({{0x300, 0x36f}, {0x1dc0, 0x1dff}, {0x20d0, 0x20ff}, {0xfe20, 0xfe2f}});

constexpr bool isLetter(const std::uint32_t point) { return isInOneOf(kLetters, point); }
constexpr bool isCommonMark(const std::uint32_t point) { return isInOneOf(kCommonMarks, point); }

static_assert(isLetter(U'ō') && isLetter(U'λ') && isLetter(U'ἀ'), "a macron and Greek");
static_assert(!isLetter(0x301) && !isLetter(U'⸢') && !isLetter(0x37e), "a mark, a half bracket and Greek's ;");

struct WordAt {
  std::size_t begin{};
  std::size_t end{};
};

constexpr std::optional<WordAt> nextWord(const std::string_view text, const std::size_t from) {
  std::optional<WordAt> word{};
  for (auto at = from; at < text.size();) {
    const auto [value, size] = codePointAt(text, at);
    if (isLetter(value) || (word && isCommonMark(value)))
      word = WordAt{.begin = word ? word->begin : at, .end = at + size};
    else if (word)
      break;
    at += size;
  }
  return word;
}

inline std::string_view takeUntil(std::string_view& text, const char end) {
  const auto taken = text.substr(0, text.find(end));
  text.remove_prefix(std::min(taken.size() + 1, text.size()));
  return taken;
}

inline std::optional<std::uint32_t> takeNumber(std::string_view& text) {
  std::uint32_t number = 0;
  const auto* const end = text.data() + text.size();
  const auto [stop, error] = std::from_chars(text.data(), end, number);
  if (error != std::errc{} || (stop != end && *stop != ' '))
    return std::nullopt;
  text = std::string_view{stop == end ? end : stop + 1, end};
  return number;
}

inline std::optional<std::string_view> after(const std::string_view line, const std::string_view name) {
  if (!line.starts_with(name) || (line.size() > name.size() && line[name.size()] != ' '))
    return std::nullopt;
  return line.substr(std::min(name.size() + 1, line.size()));
}

inline std::string_view lineOf(const std::string_view text, const std::size_t at) {
  return text.substr(at, std::min(text.find('\n', at), text.size()) - at);
}

struct NameAndRest {
  std::string_view name{};
  std::string_view rest{};
};

constexpr NameAndRest nameAndRest(const std::string_view line) {
  const auto end = std::min(line.find(' '), line.size());
  return {.name = line.substr(0, end), .rest = line.substr(std::min(end + 1, line.size()))};
}

constexpr bool isSameIgnoringAsciiCase(const std::string_view a, const std::string_view b) {
  constexpr auto small = [](const char letter) {
    return letter >= 'A' && letter <= 'Z' ? char(letter - 'A' + 'a') : letter;
  };
  return std::ranges::equal(a, b, {}, small, small);
}

template <typename Use> void forEachLine(std::string_view lines, const Use& use) {
  while (!lines.empty())
    use(takeUntil(lines, '\n'));
}

constexpr std::size_t lineBreakAt(const std::string_view text) {
  return text.starts_with("\r\n") ? 2 : text.starts_with('\n') || text.starts_with('\r') ? 1 : 0;
}

constexpr std::size_t unseenAt(const std::string_view text) {
  constexpr std::string_view softHyphen = "\u00ad";
  if (text.starts_with(softHyphen))
    return softHyphen.size() + lineBreakAt(text.substr(softHyphen.size()));

  for (const std::string_view each : {"\u200b", "\u200c", "\u200d", "\u2060", "\ufeff"})
    if (text.starts_with(each))
      return each.size();
  return 0;
}

constexpr std::string plainTextOf(const std::string_view file) {
  std::string out{};
  out.reserve(file.size());
  for (std::size_t at = 0; at < file.size();) {
    const auto rest = file.substr(at);
    if (const auto unseen = unseenAt(rest)) {
      at += unseen;
    } else if (const auto lineBreak = lineBreakAt(rest)) {
      out += '\n';
      at += lineBreak;
    } else {
      out += file[at++];
    }
  }
  return out;
}

static_assert(plainTextOf("\ufeffGal\u00adlia\r\nest\romnis\n") == "Gallia\nest\nomnis\n");
static_assert(plainTextOf("Gal\u00ad\r\nlia \u014d\u200b") == "Gallia \u014d");

// INFO: After five first bytes the second can't be just any.
enum class Next : std::uint8_t {
  letter,
  oneMore,
  twoMore,
  threeMore,
  afterC2,
  afterE0,
  afterED,
  afterF0,
  afterF4,
  nothing,
};

using NextTable = std::array<std::array<Next, 256>, std::to_underlying(Next::nothing) + 1>;

consteval NextTable makeNextTable() {
  NextTable out{};
  for (auto& bytes : out)
    bytes.fill(Next::nothing);

  const auto allow = [&](const Next now, const std::size_t first, const std::size_t last, const Next next) {
    for (auto byte = first; byte <= last; ++byte)
      out[std::to_underlying(now)][byte] = next;
  };

  allow(Next::letter, '\t', '\n', Next::letter);
  allow(Next::letter, '\r', '\r', Next::letter);
  allow(Next::letter, ' ', '~', Next::letter);

  allow(Next::letter, 0xc2, 0xc2, Next::afterC2);
  allow(Next::letter, 0xc3, 0xdf, Next::oneMore);
  allow(Next::letter, 0xe0, 0xe0, Next::afterE0);
  allow(Next::letter, 0xe1, 0xec, Next::twoMore);
  allow(Next::letter, 0xed, 0xed, Next::afterED);
  allow(Next::letter, 0xee, 0xef, Next::twoMore);
  allow(Next::letter, 0xf0, 0xf0, Next::afterF0);
  allow(Next::letter, 0xf1, 0xf3, Next::threeMore);
  allow(Next::letter, 0xf4, 0xf4, Next::afterF4);

  allow(Next::oneMore, 0x80, 0xbf, Next::letter);
  allow(Next::twoMore, 0x80, 0xbf, Next::oneMore);
  allow(Next::threeMore, 0x80, 0xbf, Next::twoMore);

  allow(Next::afterC2, 0xa0, 0xbf, Next::letter);
  allow(Next::afterE0, 0xa0, 0xbf, Next::oneMore);
  allow(Next::afterED, 0x80, 0x9f, Next::oneMore);
  allow(Next::afterF0, 0x90, 0xbf, Next::twoMore);
  allow(Next::afterF4, 0x80, 0x8f, Next::twoMore);

  return out;
}

// TODO: Try to let gen group bytes with identical transitions. It would be smaller, so compare the speed.
inline constexpr NextTable kNext = makeNextTable();

constexpr bool isAllPlain(const std::string_view piece) {
  bool isPlain = true;
  for (const char each : piece) {
    const auto byte = std::uint8_t(each);
    isPlain &= ((byte >= ' ') & (byte <= '~')) | (byte == '\n') | (byte == '\t') | (byte == '\r');
  }
  return isPlain;
}

inline constexpr std::size_t kPiece = 64;

constexpr std::optional<std::size_t> whereUnclean(const std::string_view text) {
  auto next = Next::letter;
  for (std::size_t at = 0; at < text.size(); at += kPiece) {
    const auto piece = text.substr(at, kPiece);
    if (next == Next::letter && isAllPlain(piece))
      continue;

    for (std::size_t each = 0; each < piece.size(); ++each) {
      next = kNext[std::to_underlying(next)][std::uint8_t(piece[each])];
      if (next == Next::nothing)
        return at + each;
    }
  }
  return next == Next::letter ? std::nullopt : std::optional{text.size()};
}

constexpr bool isClean(const std::string_view text) { return !whereUnclean(text); }

static_assert(isClean("") && isClean("am\u014d\t\r\n") && isClean("\ud7ff\ue000\U0010ffff"));
static_assert(!isClean("\x01") && !isClean("\x7f"));
static_assert(!isClean("\u0080") && !isClean("\u0085") && !isClean("\u009f") && isClean("\u00a0"), "C1 controls");
static_assert(!isClean("\xc1\xbf") && !isClean("\xe0\x9f\xbf") && !isClean("\xf0\x8f\xbf\xbf"), "longer than needed");
static_assert(!isClean("\xed\xa0\x80") && !isClean("\xf4\x90\x80\x80"), "a surrogate, and past the last letter");

static_assert(whereUnclean("am\u014d\x01") == 4 && whereUnclean("am\xc5") == 3 && whereUnclean("am\xc5o") == 3);

consteval std::optional<std::size_t> whereUncleanAfter(const std::size_t plain, const std::string_view rest) {
  return whereUnclean(std::string(plain, 'a').append(rest));
}

consteval bool isCleanAcrossPieces() {
  for (auto plain = kPiece - 4; plain <= kPiece; ++plain)
    for (const std::string_view letter : {"\u014d", "\u1e53", "\U00010000"})
      if (whereUncleanAfter(plain, letter))
        return false;
  return true;
}

static_assert(isCleanAcrossPieces());
static_assert(whereUncleanAfter(kPiece - 1, "\xc5o") == kPiece && whereUncleanAfter(kPiece - 1, "\xc5") == kPiece);

constexpr std::size_t lineNumberAt(const std::string_view text, const std::size_t at) {
  return 1 + std::size_t(std::ranges::count(text.substr(0, at), '\n'));
}

inline std::string whyUnclean(const std::string_view text) {
  const auto where = whereUnclean(text);
  if (!where)
    return {};
  return "line " + std::to_string(lineNumberAt(text, *where)) + " has something that is not plain text";
}

} // namespace Sager
