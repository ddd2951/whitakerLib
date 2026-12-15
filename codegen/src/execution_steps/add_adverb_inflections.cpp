#include "execution_steps/steps.hpp"

#include "storage/entries.hpp"

void execution_steps::inflects::addAdverbInflections() {
  auto& inflects = storage::entries<word::InflectsEntry>;
  // NOTE: Fix_Adverb's two readings need an inflection identity; these rows are it, and the join never crosses them.
  inflects.push_back({.grammar = latin::inflected::Adverb{latin::Comparison::positive},
                      .stemKey = latin::StemKey{0},
                      .characterCount = latin::CharacterCount{1},
                      .ending = "e",
                      .age = latin::Age::X,
                      .frequency = latin::Frequency::B});
  inflects.push_back({.grammar = latin::inflected::Adverb{latin::Comparison::superlative},
                      .stemKey = latin::StemKey{0},
                      .characterCount = latin::CharacterCount{2},
                      .ending = "me",
                      .age = latin::Age::X,
                      .frequency = latin::Frequency::B});
}
