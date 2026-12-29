// INFO: The C binding: the generated wrappers (whitaker_c.inc), and the packed readings.
#include <whitaker.hpp>
#include "whitaker.h"

#include <bit>
#include <cstddef>
#include <new>
#include <string_view>

#pragma GCC visibility push(default)

#include "whitaker_c.inc"

static_assert(sizeof(WhitakerReading) == sizeof(whitaker::Reading));
static_assert(alignof(WhitakerReading) == alignof(whitaker::Reading));

extern "C" const WhitakerReading* whitaker_readings(const WhitakerResult* result, const size_t word) {
  const auto& all = *reinterpret_cast<const whitaker::Result*>(result);
  return reinterpret_cast<const WhitakerReading*>(whitaker::readings(all, whitaker::WordIndex{word}).data());
}

extern "C" WhitakerAnalysis whitaker_grammar(const WhitakerReading reading) {
  return std::bit_cast<WhitakerAnalysis>(grammarOf(std::bit_cast<whitaker::Reading>(reading)));
}

#pragma GCC visibility pop
