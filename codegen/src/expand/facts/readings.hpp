#pragma once

#include <vector>

#include "expand/common/reading.hpp"
#include "expand/facts/forms.hpp"
#include "types/grammar.hpp"

namespace expand {

struct Readings {
  std::vector<Reading> readings{};
};

Readings readings(const Forms& listed);

} // namespace expand
