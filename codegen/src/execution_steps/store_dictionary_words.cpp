#include "execution_steps/steps.hpp"

#include "emitter/relationship_emitter/entry_values.hpp"
#include "error/error.hpp"
#include "storage/image.hpp"
#include "word/word.hpp"

#include <whitaker.hpp>

#include <cstdint>
#include <utility>

namespace {

using namespace emitter;

void internEntries(ImageData& image) {
  // NOTE: The library numbers UNIQUES' words from its compile-time kFirstUnique, so the parsed DICTLINE must agree.
  if (word::count<word::DictlineEntry>() != std::to_underlying(whitaker::kFirstUnique))
    error::fatal("DICTLINE's words and esse differ from the library's kFirstUnique");
  if (word::dictionaryWords() > std::to_underlying(whitaker::kNoDictionaryWord))
    error::fatal("more dictionary words than kNoDictionaryWord leaves room for");
  image.dictionaries.resize(word::dictionaryWords());
  image.entries.reserve(image.dictionaries.size());
  for (std::uint32_t index = 0; index < word::count<word::DictlineEntry>(); ++index)
    image.entries.push_back(entryValues(word::entry(word::DictlineRow{index})));
  for (std::uint32_t index = 0; index < word::count<word::UniquesEntry>(); ++index)
    image.entries.push_back(entryValues(word::entry(word::UniquesRow{index})));
}

} // namespace

void execution_steps::image_data::storeDictionaryWords() {
  using storage::image;
  internEntries(image);
}
