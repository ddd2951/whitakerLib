#include "execution_steps/steps.hpp"

#include "helpers/check.hpp"
#include "src/search/image.hpp"
#include "src/search/relationship_image.hpp"
#include "storage/image.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace rel = whitaker::relationship;

namespace {

using helpers::check;

[[nodiscard]] std::uint64_t count(const rel::Section section) { return rel::section(section).count; }

template <typename Record> [[nodiscard]] bool every(const rel::Section section, const auto& fits) {
  for (std::uint64_t i = 0; i < count(section); ++i)
    if (!fits(rel::readRecord<Record>(rel::recordAt(*rel::sImage, section, i))))
      return false;
  return true;
}

// INFO: Check that every dictionary meaning decodes to the text gen encoded, including entries no reading reaches.
[[nodiscard]] bool everyDictionaryMeaningMatches(const emitter::ImageData& source) {
  if (count(rel::Section::Dictionaries) != source.dictionaries.size())
    return false;
  for (std::size_t i = 0; i < source.dictionaries.size(); ++i) {
    const std::uint32_t reference = rel::dictionary(static_cast<std::uint16_t>(i)).meaning;
    const std::uint64_t offset = reference & ((1u << rel::kMeaningOffsetBits) - 1);
    const std::uint64_t length = reference >> rel::kMeaningOffsetBits & ((1u << rel::kMeaningLengthBits) - 1);
    if (offset + length > count(rel::Section::MeaningStream))
      return false;
    char meaning[whitaker::kMeaningBytes];
    rel::decodeMeaning(reference, meaning);
    if (std::string_view{meaning} != std::string_view{source.meanings.blob().data() + source.dictionaries[i].meaning})
      return false;
  }
  return true;
}

// INFO: The records only the addon search and analyzeTrimmed read, which checkImageReadings' walk never reaches: each
//  stays inside its tables, and the two tables it searches are sorted.
void validateAddonSearchRecords() {
  const std::uint64_t pool = rel::section(rel::Section::Strings).bytes;
  const auto inPool = [pool](const std::uint32_t offset) { return offset < pool; };
  const auto text = [](const std::uint32_t offset) { return std::string_view{rel::sImage->strings + offset}; };
  const auto part = [](const latin::Part value) { return latin::isPart(std::to_underlying(value)); };

  check(pool != 0 && rel::sImage->strings[pool - 1] == '\0', "the string pool ends with a terminator");
  check(everyDictionaryMeaningMatches(storage::image), "every dictionary meaning decodes to its text");
  check(every<rel::ClassRowRecord>(rel::Section::ClassRows,
                                   [&](const rel::ClassRowRecord& r) {
                                     return r.inflect < count(rel::Section::Inflections) &&
                                            r.description < count(rel::Section::Grammars);
                                   }),
        "every class row names an inflection and a grammar");
  check(every<rel::ClassRecord>(
            rel::Section::Classes,
            [&](const rel::ClassRecord& r) { return rel::end(rel::rows(r)) <= count(rel::Section::ClassRows); }),
        "every class's rows are class rows");
  check(every<rel::InflectionRecord>(
            rel::Section::Inflections,
            [&](const rel::InflectionRecord& r) { return inPool(r.ending) && r.stemKey <= latin::kStemKeyMaximum; }),
        "every inflection's ending and stem key are valid");
  std::string_view previous{};
  check(every<rel::EndingRecord>(rel::Section::Endings,
                                 [&](const rel::EndingRecord& r) {
                                   if (!inPool(r.text) ||
                                       rel::end(rel::inflections(r)) > count(rel::Section::Inflections) ||
                                       (previous.data() != nullptr && !(previous < text(r.text))))
                                     return false;
                                   previous = text(r.text);
                                   return true;
                                 }),
        "the endings are sorted and name inflections");
  std::pair<std::uint16_t, std::string_view> before{};
  bool first = true;
  check(every<rel::InflectionLabelRecord>(rel::Section::InflectionLabels,
                                          [&](const rel::InflectionLabelRecord& r) {
                                            if (!inPool(r.ending) || r.description >= count(rel::Section::Grammars))
                                              return false;
                                            const auto key = std::pair{r.description, text(r.ending)};
                                            if (!first && !(before < key))
                                              return false;
                                            before = key, first = false;
                                            return true;
                                          }),
        "the inflection labels are sorted and name grammars");
  previous = {};
  check(every<rel::StemRecord>(rel::Section::Stems,
                               [&](const rel::StemRecord& r) {
                                 return r.dictionary < count(rel::Section::Dictionaries) &&
                                        (r.stemKey <= latin::kStemKeyMaximum || r.stemKey == rel::kPlainPassOnly) &&
                                        part(rel::part(r)) && rel::part(r) != latin::Part::any;
                               }),
        "the stems name dictionary entries");

  const auto& image = storage::image;
  const auto& strings = image.addonText.blob();
  check(!strings.empty() && strings.back() == '\0', "the add-on text pool ends with a terminator");
  check(std::ranges::is_sorted(image.addons, {}, &emitter::Addon::kind), "the add-ons are grouped by kind");
  for (std::size_t i = 0; i < image.addons.size(); ++i) {
    const auto& addon = image.addons[i];
    check(addon.id == i, "an add-on's id is its place");
    check(addon.fix < strings.size() && addon.meaning < strings.size() &&
              latin::isAddonKind(std::to_underlying(addon.kind)) && part(addon.root) && part(addon.targetPart) &&
              addon.rootStemKey <= latin::kStemKeyMaximum && addon.targetStemKey <= latin::kStemKeyMaximum &&
              rel::end(addon.rows) <= count(rel::Section::ClassRows),
          "the add-on text, parts, keys and rows are valid");
    const std::string_view fix{strings.data() + addon.fix};
    check(fix.size() == addon.fixLength, "the add-on spelling has its stored length");
    check(addon.kind == latin::AddonKind::prefix || addon.kind == latin::AddonKind::suffix || fix.size() >= 2,
          "facts::kMaxAddonSteps needs tackons, tickons and packons at least two letters long");
  }
}

} // namespace

void execution_steps::image_file::checkAddonTables() { validateAddonSearchRecords(); }
