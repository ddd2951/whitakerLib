#pragma once

#include <cstddef>
#include <optional>
#include <vector>
#include <type_traits>

#include "expand/common/form.hpp"
#include "expand/common/reading.hpp"
#include "expand/facts/sorted.hpp"
#include "types/grammar.hpp"

namespace expand {

struct AdverbCorrections {
  struct Correction {
    std::size_t after{};
    Form form{};
  };
  static_assert(std::is_trivially_copyable_v<Correction>);
  std::vector<Correction> corrections{};
};

AdverbCorrections adverbCorrections(const Sorted& sorted);

} // namespace expand
