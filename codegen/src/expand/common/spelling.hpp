#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "facts.hpp"
#include "expand/common/form.hpp"

namespace expand {

// INFO: Same spelling, and which comes first, compared over the folded letter, so `iam` and `jam` are one spelling.
inline constexpr auto kKeyCharacters = [] {
  std::array<unsigned char, 256> keys{};
  for (unsigned c = 0; c < keys.size(); ++c) {
    const int index = facts::letterIndex(static_cast<char>(c));
    keys[c] = index < 0 ? 0 : static_cast<unsigned char>(index + 1);
  }
  return keys;
}();

[[nodiscard]] constexpr unsigned keyCharacter(const char c) { return kKeyCharacters[static_cast<unsigned char>(c)]; }

[[nodiscard]] constexpr bool spellingLess(const std::string_view a, const std::string_view b) {
  const std::size_t n = a.size() < b.size() ? a.size() : b.size();
  for (std::size_t i = 0; i < n; ++i) {
    const unsigned ca = keyCharacter(a[i]), cb = keyCharacter(b[i]);
    if (ca != cb)
      return ca < cb;
  }
  return a.size() < b.size();
}

[[nodiscard]] constexpr bool spellingEqual(const std::string_view a, const std::string_view b) {
  if (a.size() != b.size())
    return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (keyCharacter(a[i]) != keyCharacter(b[i]))
      return false;
  return true;
}

} // namespace expand
