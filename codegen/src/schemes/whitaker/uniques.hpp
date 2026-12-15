#pragma once

#include <cstddef>

#include <word_source_config.hpp>

#include "schemes/whitaker/uniques_rules.hpp"

namespace source::scheme::uniques {

inline constexpr std::size_t kEntriesPerFile{whitaker::word_source::kUniquesEntries};
inline constexpr std::size_t kLinesPerFile{kEntriesPerFile * kLinesPerEntry};

} // namespace source::scheme::uniques
