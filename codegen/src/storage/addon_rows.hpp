#pragma once

#include "types/grammar.hpp"
#include "word/entries.hpp"
#include "util/reflect_util.hpp"

#include <array>
#include <cstddef>
#include <vector>

namespace storage {

using AddonRows = std::array<std::vector<word::AddonsRow>, util::kEnumerators<latin::AddonKind>.size()>;

inline AddonRows addonRows{};

} // namespace storage
