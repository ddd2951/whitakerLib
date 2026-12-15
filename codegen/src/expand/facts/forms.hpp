#pragma once

#include <vector>

#include "expand/common/spelling.hpp"
#include "expand/facts/adverb_corrections.hpp"
#include "expand/facts/sorted.hpp"

namespace expand {

// NOTE: Readings and Swept line up with Forms by position.
struct Forms {
  std::vector<Form> forms{};
};

Forms forms(const Sorted& sorted, const AdverbCorrections& corrections);

} // namespace expand
