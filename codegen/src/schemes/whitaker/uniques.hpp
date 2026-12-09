#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include <word_source_config.hpp>

#include "latin.hpp"
#include "word/entries.hpp"

namespace source::scheme::uniques {

inline constexpr std::string_view kPath{"data/source/UNIQUES.LAT"};
inline constexpr std::size_t kLinesPerEntry{word::linesOf<word::UniquesEntry>()};
inline constexpr std::size_t kEntriesPerFile{whitaker::word_source::kUniquesEntries};
inline constexpr std::size_t kLinesPerFile{kEntriesPerFile * kLinesPerEntry};

inline constexpr char kTrailingPadding{' '};
inline constexpr std::string_view kWhitespace{" "};
inline constexpr std::size_t kMaxFields{14};

inline constexpr std::array kParts{latin::Part::noun, latin::Part::pronoun, latin::Part::adjective, latin::Part::verb};

} // namespace source::scheme::uniques
