#pragma once

#include <cstddef>

#include <word_source_config.hpp>

#include "schemes/whitaker/addons_rules.hpp"

namespace source::scheme::addons {

inline constexpr std::size_t kEntriesPerFile{whitaker::word_source::kAddonsEntries};
inline constexpr std::size_t kLinesPerFile{whitaker::word_source::kAddonsLines};

} // namespace source::scheme::addons
