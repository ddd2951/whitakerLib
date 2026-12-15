#pragma once

#include <cstddef>

#include <word_source_config.hpp>

#include "schemes/whitaker/inflects_rules.hpp"

namespace source::scheme::inflects {

inline constexpr std::size_t kEntriesPerFile{whitaker::word_source::kInflectsEntries};
inline constexpr std::size_t kLinesPerFile{whitaker::word_source::kInflectsLines};

} // namespace source::scheme::inflects
