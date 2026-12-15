#include "word.hpp"

#include "source/source.hpp"

word::DictlineRow word::esse() { return {static_cast<std::uint32_t>(source::count<DictlineEntry>())}; }
word::InflectsRow word::adverbPositive() { return {static_cast<std::uint32_t>(source::count<InflectsEntry>())}; }
word::InflectsRow word::adverbSuperlative() { return {adverbPositive().value + 1}; }

std::uint32_t word::uniqueBase() { return count<DictlineEntry>(); }
std::uint32_t word::dictionaryWords() { return count<DictlineEntry>() + count<UniquesEntry>(); }
