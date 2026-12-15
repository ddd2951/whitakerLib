#pragma once

#include <vector>

#include "expand/common/spelling.hpp"
#include "types/grammar.hpp"

namespace expand {

struct Uniques {
  std::vector<Form> forms{};
};

Uniques uniques();

} // namespace expand
