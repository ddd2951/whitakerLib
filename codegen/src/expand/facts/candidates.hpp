#pragma once

#include <vector>

#include "expand/common/spelling.hpp"
#include "types/grammar.hpp"

namespace expand {

struct Candidates {
  std::vector<char> spellings{};
  std::vector<Form> forms{};
};

Candidates candidates();

} // namespace expand
