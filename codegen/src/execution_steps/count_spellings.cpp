#include "execution_steps/steps.hpp"

#include "emitter/relationship_emitter/rendered_analysis.hpp"
#include "expand/expand.hpp"
#include "storage/image.hpp"
#include "storage/spellings.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace rel = whitaker::relationship;

namespace {

using namespace emitter;

// INFO: The header's counts: each spelling with a kept reading, and each whose every reading List_Sweep trims, which
//  still answers with its "*" (seque: sequor's active imperative; relin under relinque).
void countSpellings(const std::vector<std::string>& spellings, ImageData& image) {
  std::unordered_map<std::string, unsigned> readings{};
  for (const std::string& spelling : spellings) {
    const unsigned count = ++readings[spelling];
    assert(count <= rel::kMaximumResultsPerSpelling);
  }
  // INFO: List_Sweep's Trimmed: a reading left out for its stem, age or frequency; not a duplicate.
  for (std::size_t index = 0; index < expand::resultCount(); ++index) {
    const expand::ResultIndex result{index};
    const expand::Fate fate = expand::fate(result);
    if (fate == expand::Fate::kept || fate == expand::Fate::duplicate)
      continue;
    readings.try_emplace(normalize(expand::spelling(result)), 0);
  }
  image.spellingCount = static_cast<std::uint32_t>(readings.size());
  image.resultCount = static_cast<std::uint32_t>(spellings.size());
}

} // namespace

void execution_steps::image_data::countSpellings() {
  using ::countSpellings;
  using storage::image;
  using storage::spellings;
  countSpellings(spellings, image);
}
