#include "execution_steps/steps.hpp"

#include "storage/ending_ids.hpp"
#include "storage/ending_spellings.hpp"
#include "storage/endings.hpp"
#include "storage/reversed.hpp"

namespace rel = whitaker::relationship;

void execution_steps::lookup_tables::numberEndings() {
  using storage::endingIds;
  using storage::endings;
  using storage::endingSpellings;
  using storage::reversed;
  for (const std::string& text : endingSpellings) {
    const rel::Run run{endings++, 1};
    endingIds.emplace(text, run.first);
    reversed.emplace(std::string(text.rbegin(), text.rend()), run);
  }
}
