#include "source.hpp"

#include "source/schemes.hpp"
#include "storage/lines.hpp"
#include "storage/records.hpp"

#include <array>
#include <cstddef>
#include <meta>
#include <string_view>

namespace {

namespace scheme = source::scheme;

using storage::lines;

using storage::records;

template <std::meta::info file> source::Lines<file> recordLines(const std::size_t entry) {
  source::Lines<file> out{};
  for (std::size_t part = 0; part < out.size(); ++part)
    out[part] = lines<file>[records<file>[entry * out.size() + part]];
  return out;
}

template <std::meta::info file> std::size_t firstLineNumber(const std::size_t entry) {
  return records<file>[entry * [:file:] ::kLinesPerEntry] + 1;
}

} // namespace

std::string_view source::dictline(const DictlineIndex entry) { return recordLines<^^scheme::dictline>(entry.value)[0]; }
std::string_view source::inflects(const InflectsIndex entry) { return recordLines<^^scheme::inflects>(entry.value)[0]; }
source::UniquesLines source::uniques(const UniquesIndex entry) { return recordLines<^^scheme::uniques>(entry.value); }
source::AddonsLines source::addons(const AddonsIndex entry) { return recordLines<^^scheme::addons>(entry.value); }

std::size_t source::lineNumber(const DictlineIndex entry) { return firstLineNumber<^^scheme::dictline>(entry.value); }
std::size_t source::lineNumber(const InflectsIndex entry) { return firstLineNumber<^^scheme::inflects>(entry.value); }
std::size_t source::lineNumber(const UniquesIndex entry) { return firstLineNumber<^^scheme::uniques>(entry.value); }
std::size_t source::lineNumber(const AddonsIndex entry) { return firstLineNumber<^^scheme::addons>(entry.value); }
