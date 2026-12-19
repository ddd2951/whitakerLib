#pragma once

#include "src/search/relationship_schema.hpp"
#include "string_section.hpp"
#include "readings/tables.hpp"

#include <array>
#include <cstdint>
#include <type_traits>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace emitter {

namespace rel = whitaker::relationship;

// INFO: Gen writes these records to generated/addons.h. The fix and meaning
//  fields are byte offsets into ImageData::addonText.
struct Addon {
  std::uint32_t fix{};
  std::uint32_t meaning{};
  rel::Run rows{};
  std::array<std::uint16_t, 4> target{};
  std::uint16_t id{};
  std::uint8_t fixLength{};
  latin::AddonKind kind{};
  latin::Part root{};
  latin::Part targetPart{};
  std::uint8_t rootStemKey{};
  std::uint8_t targetStemKey{};
  char connectingLetter{};
  std::uint8_t targetRules{};
  char firstLetterAsSpelled{};
};
static_assert(std::is_trivially_copyable_v<Addon>);

struct ImageData {
  TwoEnded twoEnded{};
  StringSection strings{};
  // INFO: The plain dictionary text that encodeMeanings packs into the image.
  StringSection meanings{};
  StringSection addonText{};
  std::vector<std::uint32_t> stemPatterns{};
  std::vector<rel::DictionaryRecord> dictionaries{};
  std::vector<latin::Analysis> grammars{};
  std::vector<rel::Entry> entries{};
  std::vector<Addon> addons{};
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

// INFO: Strip WORDS' leading continuation markers ('|'), then any leading spaces.
[[nodiscard]] inline std::string_view shownMeaning(std::string_view meaning) {
  meaning.remove_prefix(std::min(meaning.find_first_not_of('|'), meaning.size()));
  meaning.remove_prefix(std::min(meaning.find_first_not_of(' '), meaning.size()));
  return meaning;
}

} // namespace emitter
