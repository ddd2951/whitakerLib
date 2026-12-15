#pragma once

#include <cstdint>
#include <vector>

#include "expand/facts/forms.hpp"
#include "expand/facts/readings.hpp"

namespace expand {

enum class Fate : std::uint8_t {
  kept,
  stemNotAllowed,
  rare,
  duplicate,
};

struct Swept {
  std::vector<Fate> fates{};
};

// INFO: List_Sweep per spelling; the kept forms come first.
Swept listSweep(Forms& listed, Readings& readings);

} // namespace expand
