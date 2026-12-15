#pragma once

#include "latin.hpp"
#include "search/relationship_schema.hpp"
#include <string>
#include <vector>

namespace storage {

struct SourceStem {
  std::string text{};
  unsigned dictionary{}, column{}, flags{}, klass{};
  unsigned stemKey = whitaker::relationship::kPlainPassOnly;
  latin::Part part = latin::Part::none;
};

inline std::vector<SourceStem> stems{};

} // namespace storage
