#include "execution_steps/steps.hpp"

#include "storage/addon_rows.hpp"
#include "storage/entries.hpp"

#include <cstddef>
#include <utility>

namespace {

using storage::AddonRows;

[[nodiscard]] AddonRows classifyAddons() {
  AddonRows result{};
  for (word::AddonsRow row{}; row.value < word::count<word::AddonsEntry>(); ++row.value)
    result[std::to_underlying(word::entry(row).kind)].push_back(row);
  return result;
}

} // namespace

void execution_steps::image_data::classifyAddons() {
  using ::classifyAddons;
  using storage::addonRows;
  addonRows = classifyAddons();
}
