#pragma once

#include "accusative_infinitive.hpp"
#include "compound_with_sum.hpp"
#include "finite_subject.hpp"
#include "participle_with_esse.hpp"
#include "preposition_object.hpp"
#include "relative_antecedent.hpp"

#include <iterator>
#include <string_view>

namespace whitaker::grammar {

inline constexpr Rule kRules[]{
    accusative_infinitive::enrolled, compound_with_sum::enrolled,  finite_subject::enrolled,
    participle_with_esse::enrolled,  preposition_object::enrolled, relative_antecedent::enrolled,
};

constexpr bool uniqueLinkKinds() {
  for (std::size_t a = 0; a < std::size(kRules); ++a)
    for (std::size_t b = a + 1; b < std::size(kRules); ++b)
      if (kRules[a].linkKind == kRules[b].linkKind)
        return false;
  return true;
}
static_assert(uniqueLinkKinds());

constexpr const Rule* findRule(const std::string_view id) {
  for (const auto& rule : kRules)
    if (rule.id == id)
      return &rule;
  return nullptr;
}

} // namespace whitaker::grammar
