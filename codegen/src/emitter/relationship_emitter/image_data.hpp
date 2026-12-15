#pragma once

#include "src/search/relationship_schema.hpp"
#include "string_section.hpp"
#include "readings/tables.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace emitter {

namespace rel = whitaker::relationship;

struct ImageData {
  TwoEnded twoEnded{};
  StringSection strings{};
  std::vector<std::uint32_t> stemPatterns{};
  std::vector<rel::DictionaryRecord> dictionaries{};
  std::vector<latin::Analysis> grammars{};
  std::vector<rel::Entry> entries{};
  std::vector<rel::AddonRecord> addons{};
  std::vector<rel::ClassRecord> classes{};
  std::vector<rel::ClassRowRecord> classRows{};
  std::vector<rel::InflectionRecord> inflections{};
  std::vector<rel::EndingRecord> endings{};
  std::vector<rel::InflectionLabelRecord> inflectionLabels{};
  std::vector<rel::TrimmedReadingRecord> trimmedReadings{};
  std::vector<rel::StemRecord> stems{};
  // INFO: The stem rows grouped by dictionary word, and where each word's rows start, as FrontRuns for spellings.
  std::vector<std::uint16_t> dictionaryStemRuns{}, dictionaryStems{};
  // INFO: For each stem row, what folding took from its source spelling (markStemLetters).
  std::vector<std::uint16_t> stemLetters{};
  // INFO: Who made each source and its licence, as each source words it (writeLicence).
  std::string licence{};
  std::uint32_t spellingCount{}, resultCount{};
};

} // namespace emitter
