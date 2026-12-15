#pragma once

#include "storage/entries.hpp"
#include "word/entries.hpp"

#include <cstdint>

namespace word {

// INFO: Gen adds esse after DICTLINE (addEsse) and two adverb inflections after INFLECTS (addAdverbInflections).
[[nodiscard]] DictlineRow esse();
[[nodiscard]] InflectsRow adverbPositive();
[[nodiscard]] InflectsRow adverbSuperlative();

template <typename R> [[nodiscard]] std::uint32_t count() {
  return static_cast<std::uint32_t>(storage::entries<R>.size());
}
// INFO: UNIQUES' words are numbered after DICTLINE's.
[[nodiscard]] std::uint32_t uniqueBase();
[[nodiscard]] std::uint32_t dictionaryWords();

template <typename R> [[nodiscard]] const R& entry(const Row<R> row) { return storage::entries<R>[row.value]; }

} // namespace word
