#pragma once

#include <whitaker.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

namespace whitaker::marks {

struct Plain {
  char32_t marked{};
  std::string_view plain{};
};

// INFO: The marked letters Latin texts use, and the plain letters WORDS reads them as: long marks, breves, diaereses,
//  accents, and the ligatures æ and œ.
// clang-format off: a table
inline constexpr Plain kPlain[]{
    {U'Ā', "A"}, {U'ā', "a"}, {U'Ē', "E"}, {U'ē', "e"}, {U'Ī', "I"}, {U'ī', "i"}, {U'Ō', "O"}, {U'ō', "o"},
    {U'Ū', "U"}, {U'ū', "u"}, {U'Ȳ', "Y"}, {U'ȳ', "y"},
    {U'Ă', "A"}, {U'ă', "a"}, {U'Ĕ', "E"}, {U'ĕ', "e"}, {U'Ĭ', "I"}, {U'ĭ', "i"}, {U'Ŏ', "O"}, {U'ŏ', "o"},
    {U'Ŭ', "U"}, {U'ŭ', "u"},
    {U'Ä', "A"}, {U'ä', "a"}, {U'Ë', "E"}, {U'ë', "e"}, {U'Ï', "I"}, {U'ï', "i"}, {U'Ö', "O"}, {U'ö', "o"},
    {U'Ü', "U"}, {U'ü', "u"}, {U'Ÿ', "Y"}, {U'ÿ', "y"},
    {U'Á', "A"}, {U'á', "a"}, {U'É', "E"}, {U'é', "e"}, {U'Í', "I"}, {U'í', "i"}, {U'Ó', "O"}, {U'ó', "o"},
    {U'Ú', "U"}, {U'ú', "u"}, {U'Ý', "Y"}, {U'ý', "y"},
    {U'À', "A"}, {U'à', "a"}, {U'È', "E"}, {U'è', "e"}, {U'Ì', "I"}, {U'ì', "i"}, {U'Ò', "O"}, {U'ò', "o"},
    {U'Ù', "U"}, {U'ù', "u"},
    {U'Â', "A"}, {U'â', "a"}, {U'Ê', "E"}, {U'ê', "e"}, {U'Î', "I"}, {U'î', "i"}, {U'Ô', "O"}, {U'ô', "o"},
    {U'Û', "U"}, {U'û', "u"},
    {U'Æ', "Ae"}, {U'æ', "ae"}, {U'Œ', "Oe"}, {U'œ', "oe"},
};
// clang-format on

// INFO: The plain letters a marked letter is read as, or nothing for a character kPlain does not hold.
[[nodiscard]] constexpr std::string_view plainOf(const char32_t c) {
  for (const auto [marked, plain] : kPlain)
    if (marked == c)
      return plain;
  return {};
}
static_assert(plainOf(U'ō') == "o" && plainOf(U'æ') == "ae" && plainOf(U'ç').empty());

// INFO: Combining marks follow the letter they mark, and fold to nothing.
[[nodiscard]] constexpr bool combining(const char32_t c) { return c >= 0x300 && c <= 0x36F; }

// INFO: The spelling with its marked letters made plain, written into `out`, and its size; nothing when that is past
//  kMaxWordLength. Any other character stays as written.
[[nodiscard]] constexpr std::optional<std::size_t> fold(const std::string_view written,
                                                        char (&out)[kMaxWordLength]) {
  std::size_t size = 0;
  for (std::size_t i = 0; i < written.size();) {
    const auto lead = static_cast<unsigned char>(written[i]);
    const bool twoByte = (lead & 0xE0) == 0xC0 && i + 1 < written.size();
    const char32_t c = twoByte ? (char32_t(lead & 0x1F) << 6) | (static_cast<unsigned char>(written[i + 1]) & 0x3F) : 0;
    const std::size_t taken = twoByte ? 2 : 1;
    const std::string_view plain = combining(c)            ? std::string_view{}
                                   : !plainOf(c).empty() ? plainOf(c)
                                                         : written.substr(i, taken);
    if (plain.size() > kMaxWordLength - size)
      return std::nullopt;
    for (const char p : plain)
      out[size++] = p;
    i += taken;
  }
  return size;
}
static_assert([] {
  char out[kMaxWordLength]{};
  const auto size = fold("Poëtārum", out);
  return size && std::string_view{out, *size} == "Poetarum";
}());

} // namespace whitaker::marks
