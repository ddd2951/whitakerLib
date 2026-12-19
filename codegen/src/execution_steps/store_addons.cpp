#include "execution_steps/steps.hpp"

#include "emitter/relationship_emitter/rendered_analysis.hpp"
#include "helpers/addon_value.hpp"
#include "helpers/check.hpp"
#include "storage/addon_rows.hpp"
#include "storage/image.hpp"
#include "storage/suffix_base.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace emitter;
using helpers::addonValue;
using storage::AddonRows;

[[nodiscard]] char firstLetter(const std::string_view fix) { return fix.empty() ? '\0' : fix.front(); }

[[nodiscard]] Addon makeAddon(const latin::addon::Prefix& prefix, const std::string_view meaning,
                              const latin::AddonKind kind, StringSection& addonText) {
  return Addon{
      .fix = addonText.intern(normalize(prefix.fix)),
      .meaning = addonText.intern(meaning),
      .kind = kind,
      .root = prefix.from,
      .targetPart = prefix.to,
      .connectingLetter = prefix.connect,
      .firstLetterAsSpelled = firstLetter(prefix.fix),
  };
}

void writeAddonTarget(Addon& result, const latin::addon::Target& value) {
  result.targetPart = latin::partOf(value);
  std::visit(
      [&result](const auto& target) {
        using Target = std::remove_cvref_t<decltype(target)>;
        if constexpr (std::is_same_v<Target, latin::Noun>) {
          result.target = {addonValue(target.declension), addonValue(target.declensionVariant),
                           addonValue(target.gender), addonValue(target.nounKind)};
        } else if constexpr (std::is_same_v<Target, latin::Pronoun>) {
          result.target = {addonValue(target.declension), addonValue(target.declensionVariant),
                           addonValue(target.pronounKind), 0};
        } else if constexpr (std::is_same_v<Target, latin::Packon>) {
          result.target = {addonValue(target.declension), addonValue(target.declensionVariant),
                           addonValue(target.packonKind), 0};
        } else if constexpr (std::is_same_v<Target, latin::Adjective>) {
          result.target = {addonValue(target.declension), addonValue(target.declensionVariant),
                           addonValue(target.comparison), 0};
        } else if constexpr (std::is_same_v<Target, latin::Numeral>) {
          result.target = {addonValue(target.declension), addonValue(target.declensionVariant),
                           addonValue(target.numeralSort), addonValue(target.numeralValue)};
        } else if constexpr (std::is_same_v<Target, latin::Adverb>) {
          result.target = {addonValue(target.comparison), 0, 0, 0};
        } else if constexpr (std::is_same_v<Target, latin::Verb>) {
          result.target = {addonValue(target.conjugation), addonValue(target.conjugationVariant),
                           addonValue(target.verbKind), 0};
        } else if constexpr (!std::is_same_v<Target, latin::addon::Any>) {
          static_assert(false, "an add-on target kind with no layout");
        }
      },
      value);
}

[[nodiscard]] Addon makeAddon(const latin::addon::Suffix& addon, const std::string_view meaning,
                              const latin::AddonKind kind, StringSection& addonText) {
  Addon result{
      .fix = addonText.intern(normalize(addon.fix)),
      .meaning = addonText.intern(meaning),
      .kind = kind,
      .root = addon.from,
      .rootStemKey = addon.fromKey.value,
      .targetStemKey = addon.toKey.value,
      .connectingLetter = addon.connect,
      .firstLetterAsSpelled = firstLetter(addon.fix),
  };
  writeAddonTarget(result, addon.grammar);
  return result;
}

[[nodiscard]] Addon makeAddon(const latin::addon::Tackon& tackon, const std::string_view meaning,
                              const latin::AddonKind kind, StringSection& addonText) {
  Addon result{
      .fix = addonText.intern(normalize(tackon.fix)),
      .meaning = addonText.intern(meaning),
      .kind = kind,
      .root = latin::Part::any,
      .firstLetterAsSpelled = firstLetter(tackon.fix),
  };
  writeAddonTarget(result, tackon.grammar);
  return result;
}

std::size_t internAddons(const AddonRows& addonRows, ImageData& image) {
  for (const std::vector<word::AddonsRow>& rows : addonRows)
    for (const word::AddonsRow row : rows) {
      const word::AddonsEntry& addon = word::entry(row);
      Addon stored = std::visit(
          [&](const auto& value) { return makeAddon(value, addon.meaning, addon.kind, image.addonText); }, addon.addon);
      const std::string_view fix{image.addonText.blob().data() + stored.fix};
      helpers::check(image.addons.size() < std::numeric_limits<std::uint16_t>::max() &&
                         fix.size() <= std::numeric_limits<std::uint8_t>::max(),
                     "the add-on id and spelling length fit");
      stored.id = static_cast<std::uint16_t>(image.addons.size());
      stored.fixLength = static_cast<std::uint8_t>(fix.size());
      image.addons.push_back(stored);
    }
  std::size_t first = 0;
  for (std::size_t kind = 0; kind < std::to_underlying(latin::AddonKind::suffix); ++kind)
    first += addonRows[kind].size();
  return first;
}

} // namespace

void execution_steps::image_data::storeAddons() {
  using storage::addonRows;
  using storage::image;
  using storage::suffixBase;
  suffixBase = internAddons(addonRows, image);
}
