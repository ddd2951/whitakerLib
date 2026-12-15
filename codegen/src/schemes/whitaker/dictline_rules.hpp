#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "latin.hpp"
#include "source/file.hpp"
#include "word/entries.hpp"

namespace source::scheme::dictline {

inline constexpr std::string_view kPath{pathOf<word::DictlineEntry>()};

inline constexpr std::size_t kGrammarMaxFields{4};

inline constexpr std::array kParts{latin::Part::noun,        latin::Part::pronoun,     latin::Part::verb,
                                   latin::Part::adjective,   latin::Part::numeral,     latin::Part::packon,
                                   latin::Part::adverb,      latin::Part::preposition, latin::Part::conjunction,
                                   latin::Part::interjection};

inline constexpr char kFieldSeparator{' '};

} // namespace source::scheme::dictline
