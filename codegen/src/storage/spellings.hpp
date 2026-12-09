#pragma once

#include "emitter/relationship_emitter/image_data.hpp"

#include <string>
#include <vector>

namespace storage {

using emitter::Analysis;

struct SpellingRow {
  std::string word{};
  Analysis analysis{};
};

inline std::vector<SpellingRow> spellings{};

} // namespace storage
