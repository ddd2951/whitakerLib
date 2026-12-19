#pragma once

// INFO: Reads the add-on tables gen writes to generated/addons.h.
#include "../../generated/addons.h"
#include "two_ended.hpp"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace whitaker::addons {

inline constexpr two_ended::Table<relationship::Node, &kAffixBackNodes> kAffixBack{};
inline constexpr two_ended::Table<relationship::Node, &kPrefixNodes> kPrefixes{};
inline constexpr two_ended::Table<relationship::Node, &kSuffixNodes> kSuffixes{};
inline constexpr two_ended::Table<std::uint16_t, &kIds> kAddonIds{};

[[nodiscard]] constexpr const Addon& addon(const std::uint16_t id) {
  static constexpr Addon empty{};
  return id < kAddons.size() ? kAddons[id] : empty;
}

[[nodiscard]] constexpr std::span<const Addon> addonsOf(const latin::AddonKind kind) {
  const auto index = std::to_underlying(kind);
  if (index >= kKinds.size())
    return {};
  const auto run = kKinds[index];
  return std::span{kAddons}.subspan(run.first, run.count);
}

[[nodiscard]] constexpr std::string_view spelling(const Addon& a) { return {kAddonText + a.fix, a.fixLength}; }

[[nodiscard]] constexpr const char* addonSpelling(const std::uint16_t id) {
  return id < kAddons.size() ? kAddonText + kAddons[id].fix : nullptr;
}

[[nodiscard]] constexpr const char* addonMeaning(const std::uint16_t id) {
  return id < kAddons.size() ? kAddonText + kAddons[id].meaning : nullptr;
}

[[nodiscard]] constexpr std::uint64_t tackonsEndingIn(const char letter) {
  return kTackonsEndingIn[static_cast<unsigned char>(letter)];
}

} // namespace whitaker::addons
