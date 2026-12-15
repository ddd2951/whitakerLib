#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "latin.hpp"
#include "source/file.hpp"
#include "word/entries.hpp"

namespace source::scheme::uniques {

inline constexpr std::string_view kPath{pathOf<word::UniquesEntry>()};

inline constexpr char kTrailingPadding{' '};
inline constexpr std::string_view kWhitespace{" "};
inline constexpr std::size_t kMaxFields{14};

inline constexpr std::array kParts{latin::Part::noun, latin::Part::pronoun, latin::Part::adjective, latin::Part::verb};

} // namespace source::scheme::uniques
