#pragma once

#include <cstddef>

#include <word_source_config.hpp>

#include "schemes/whitaker/dictline_rules.hpp"

namespace source::scheme::dictline {

inline constexpr std::size_t kEntriesPerFile{whitaker::word_source::kDictlineEntries};
inline constexpr std::size_t kLinesPerFile{kEntriesPerFile * kLinesPerEntry};

} // namespace source::scheme::dictline
