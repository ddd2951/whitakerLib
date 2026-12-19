#pragma once

#include "src/search/relationship_schema.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace emitter {

namespace rel = whitaker::relationship;

// INFO: Gen encodes dictionary meanings as paged byte symbols. References follow the order of ImageData::dictionaries.
//  Each tagged member supplies an image section.
struct EncodedMeanings {
  [[= rel::Section::MeaningStream]] std::vector<std::uint8_t> stream{};
  [[= rel::Section::MeaningEntries]] std::vector<std::uint32_t> entries{};
  [[= rel::Section::MeaningText]] std::string text{};
  [[= rel::Section::MeaningBase]] std::array<std::uint32_t, 256> base{};
  [[= rel::Section::MeaningStarts]] std::array<std::uint8_t, 1u << rel::kMeaningStateBits> startBytes{};
  std::vector<std::uint32_t> dictionaryReferences{};
};

} // namespace emitter
