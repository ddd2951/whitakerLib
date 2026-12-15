#pragma once

#include "storage/lines.hpp"
#include "storage/records.hpp"
#include "word/entries.hpp"

#include <array>
#include <cstddef>
#include <string_view>

namespace source {

template <typename R> using Lines = std::array<std::string_view, word::linesOf<R>()>;

// INFO: The entries load<R> found in the file, without the ones gen adds.
template <typename R> std::size_t count() { return storage::records<R>.size() / word::linesOf<R>(); }

template <typename R> Lines<R> lines(const word::Row<R> entry) {
  Lines<R> out{};
  for (std::size_t part = 0; part < out.size(); ++part)
    out[part] = storage::lines<R>[storage::records<R>[entry.value * out.size() + part]];
  return out;
}

template <typename R> std::size_t lineNumber(const word::Row<R> entry) {
  return storage::records<R>[entry.value * word::linesOf<R>()] + 1;
}

} // namespace source
