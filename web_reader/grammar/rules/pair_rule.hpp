#pragma once

#include <whitaker.hpp>

#include <algorithm>
#include <cstdint>

namespace whitaker::grammar {

// NOTE: The two words come from the reader's move.
inline bool applyPairRule(Sentence& sentence, const WordId first, const WordId second,
                          bool (*const rule)(const ReadingDetail&, const ReadingDetail&)) {
  const auto firstCount = readingCount(sentence, first);
  const auto secondCount = readingCount(sentence, second);
  if (first == second || firstCount == 0 || secondCount == 0)
    return false;

  constexpr std::size_t bits = 64;
  std::uint64_t supported[(kMaxSentenceReadings + bits - 1) / bits];
  std::fill_n(supported, (secondCount + bits - 1) / bits, std::uint64_t{});
  bool changed = false;
  for (std::size_t a = 0; a < firstCount; ++a) {
    const auto firstCell = *cell(sentence, first, a);
    if (disabled(sentence, firstCell))
      continue;

    const auto reading = detail(sentence, first, a);
    bool hasPartner = false;
    for (std::size_t b = 0; b < secondCount; ++b) {
      if (!disabled(sentence, *cell(sentence, second, b)) && rule(reading, detail(sentence, second, b))) {
        supported[b / bits] |= std::uint64_t{1} << (b % bits);
        hasPartner = true;
      }
    }
    if (!hasPartner)
      changed |= disableReading(sentence, firstCell) == Status::ok;
  }

  for (std::size_t b = 0; b < secondCount; ++b) {
    const auto reading = *cell(sentence, second, b);
    const bool hasPartner = (supported[b / bits] & (std::uint64_t{1} << (b % bits))) != 0;
    if (!hasPartner && !disabled(sentence, reading))
      changed |= disableReading(sentence, reading) == Status::ok;
  }
  return changed;
}

inline bool anyLivePair(const Sentence& sentence, const WordId first, const WordId second,
                        bool (*const rule)(const ReadingDetail&, const ReadingDetail&)) {
  if (first == second)
    return false;
  for (std::size_t a = 0; a < readingCount(sentence, first); ++a) {
    if (disabled(sentence, *cell(sentence, first, a)))
      continue;
    const auto reading = detail(sentence, first, a);
    for (std::size_t b = 0; b < readingCount(sentence, second); ++b)
      if (!disabled(sentence, *cell(sentence, second, b)) && rule(reading, detail(sentence, second, b)))
        return true;
  }
  return false;
}

} // namespace whitaker::grammar
