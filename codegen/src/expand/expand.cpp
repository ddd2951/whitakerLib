#include "expand.hpp"

#include "storage/kept.hpp"

#include <cstddef>

namespace {

using storage::kept;

} // namespace

std::size_t expand::resultCount() { return kept.forms.forms.size(); }

std::string_view expand::spelling(const ResultIndex result) { return kept.forms.forms[result.value].spelling; }
expand::Origin expand::origin(const ResultIndex result) { return kept.forms.forms[result.value].origin; }
expand::Reading expand::reading(const ResultIndex result) { return kept.readings.readings[result.value]; }
expand::Fate expand::fate(const ResultIndex result) { return kept.swept.fates[result.value]; }
