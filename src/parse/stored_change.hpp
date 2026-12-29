#pragma once

// INFO: A change is stored as its flags, and then only the fields they name. layout() is the one place that says in which
//  order, for writing them and for reading them. A type without some of the fields has them stepped over.
#include "parse/result.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace whitaker::parse {

// INFO: The bits of the flags, in the order of the bytes. The last two are the whole value, with no byte of their own.
inline constexpr std::uint16_t kHasAddons = 1u << 0;
inline constexpr std::uint16_t kHasRule = 1u << 1;
inline constexpr std::uint16_t kHasLabels = 1u << 2;
inline constexpr std::uint16_t kHasStemLength = 1u << 3;
inline constexpr std::uint16_t kHasEndingLength = 1u << 4;
inline constexpr std::uint16_t kHasStemText = 1u << 5;
inline constexpr std::uint16_t kHasEndingText = 1u << 6;
inline constexpr std::uint16_t kHasRoute = 1u << 7;
inline constexpr std::uint16_t kIsAdverb = 1u << 8;
inline constexpr unsigned kSyncopeShift = 9;

template <typename Value> void byte(const unsigned char*& in, Value& to) { to = Value(*in++); }

inline void labels(const unsigned char*& in, latin::Age& age, latin::Frequency& frequency) {
  age = latin::Age(*in >> 4);
  frequency = latin::Frequency(*in & 15);
  ++in;
}

void addonIds(const unsigned char*& in, auto& to, std::uint8_t& count) {
  byte(in, count);
  for (unsigned i = 0; i < count; ++i, in += 2)
    to[i] = static_cast<std::uint16_t>(in[0] | unsigned(in[1]) << 8);
}

void letters(const unsigned char*& in, auto& to, std::uint8_t& count) {
  byte(in, count);
  std::copy_n(in, count, to.begin());
  in += count;
}

// INFO: These two copy nothing, and point at the bytes where they are stored.
inline void addonIds(const unsigned char*& in, const unsigned char*& to, std::uint8_t& count) {
  byte(in, count);
  to = in;
  in += 2 * count;
}

inline void letters(const unsigned char*& in, const unsigned char*& to, std::uint8_t& count) {
  byte(in, count);
  to = in;
  in += count;
}

template <typename Value> void byte(unsigned char*& out, const Value from) {
  *out++ = static_cast<unsigned char>(from);
}

inline void labels(unsigned char*& out, const latin::Age age, const latin::Frequency frequency) {
  byte(out, unsigned(std::to_underlying(age)) << 4 | std::to_underlying(frequency));
}

void addonIds(unsigned char*& out, const auto& from, const std::uint8_t count) {
  byte(out, count);
  for (unsigned i = 0; i < count; ++i) {
    byte(out, from[i]);
    byte(out, from[i] >> 8);
  }
}

void letters(unsigned char*& out, const auto& from, const std::uint8_t count) {
  byte(out, count);
  for (unsigned i = 0; i < count; ++i)
    byte(out, from[i]);
}

template <typename Byte, typename Fields>
[[gnu::always_inline]] inline void layout(Byte*& at, Fields& fields, const unsigned flags) {
  if (flags & kHasAddons)
    addonIds(at, fields.addons, fields.addonCount);

  if (flags & kHasRule) {
    if constexpr (requires { fields.spellingRule; })
      byte(at, fields.spellingRule);
    else
      ++at;
  }
  if (flags & kHasLabels) {
    if constexpr (requires { fields.age; })
      labels(at, fields.age, fields.frequency);
    else
      ++at;
  }

  if (flags & kHasStemLength)
    byte(at, fields.stemLength);
  if (flags & kHasEndingLength)
    byte(at, fields.endingLength);
  if (flags & kHasStemText)
    letters(at, fields.stemText, fields.stemTextLength);
  if (flags & kHasEndingText)
    letters(at, fields.endingText, fields.endingTextLength);

  if (flags & kHasRoute) {
    if constexpr (requires { fields.route; })
      byte(at, fields.route);
    else
      ++at;
  }
}

// INFO: Where a reading's change stands in the Result. Only for a reading that has one.
[[nodiscard]] inline const unsigned char* storedChange(const Result& result, const WordIndex word, const Reading& r) {
  using boundary::Access;
  const auto* const changes = Access::data(result) + Access::words(result)[std::to_underlying(word)].firstData +
                              spelling(result, word).size() + 2;
  const unsigned at = unsigned(r.changes - 1) * 2;
  return changes + (changes[at] | unsigned(changes[at + 1]) << 8);
}

} // namespace whitaker::parse
