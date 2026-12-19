#pragma once

// INFO: Experimental affix marks. They replace text searches, never licensing, sweep groups or pass conditions.
#include "addons.hpp"

#include <type_traits>

namespace whitaker::affix_walks {
namespace rel = relationship;
inline constexpr two_ended::Table<rel::EndingRecord, rel::Section::Endings> kEndings{};

struct Marks {
  static constexpr unsigned kCuts = facts::kMaxWordCharacters + 1;
  std::array<std::array<rel::Run, kCuts>, kCuts> stemAt{};
  std::array<std::uint32_t, kCuts> stemCuts{};
  std::uint32_t walked{};
  // INFO: An add-on's id is its place in the one table of add-ons, so marks are bits a loop can visit in table order.
  using Bits = std::array<std::uint64_t, (addons::kAddons.size() + 63) / 64>;
  Bits prefixes{};
  Bits suffixes{};
  std::array<std::uint32_t, addons::kAddons.size()> suffixCuts{};

  // INFO: Return the first marked id at or after from. Return the add-on count when there are no marks left.
  [[nodiscard]] static unsigned next(const Bits& bits, const unsigned from) {
    for (unsigned w = from / 64; w < bits.size(); ++w)
      if (const std::uint64_t m = bits[w] & (w == from / 64 ? ~std::uint64_t{0} << (from % 64) : ~std::uint64_t{0}))
        return w * 64 + static_cast<unsigned>(std::countr_zero(m));
    return addons::kAddons.size();
  }

  template <bool Reverse> static void walk(auto nodes, const std::string_view word, auto&& terminal) {
    auto node = nodes[0];
    for (unsigned i = 0;; ++i) {
      const unsigned cut = Reverse ? static_cast<unsigned>(word.size()) - i : i;
      if (!rel::empty(node.run))
        terminal(cut, node.run);
      if (i == word.size())
        break;
      const unsigned c = static_cast<unsigned char>(word[Reverse ? cut - 1 : i]) - unsigned('a');
      if (c >= facts::kLetterCount)
        break;
      const auto bit = std::uint32_t{1} << c;
      if (!(node.mask & bit))
        break;
      node = nodes[node.first + static_cast<unsigned>(std::popcount(node.mask & (bit - 1)))];
    }
  }

  void begin(const std::string_view word) {
    walked = 0;
    prefixes.fill(0);
    // NOTE: Only the counters marked last time are non-zero.
    for (unsigned id = next(suffixes, 0); id < addons::kAddons.size(); id = next(suffixes, id + 1))
      suffixCuts[id] = 0;
    suffixes.fill(0);
    walk<false>(addons::kPrefixes, word, [&](unsigned, const rel::Run run) {
      for (auto i = run.first; i < rel::end(run); ++i)
        prefixes[addons::kAddonIds[i] / 64] |= std::uint64_t{1} << (addons::kAddonIds[i] % 64);
    });
  }

  void endings(const std::string_view word, auto&& split) {
    // INFO: The backward walk sees empty then successively longer endings, exactly the old split order.
    walk<true>(addons::kAffixBack, word, [&](const unsigned cut, const rel::Run run) {
      if (!cut)
        return;
      split(cut, rel::inflections(kEndings[run.first]));
      walk<true>(addons::kSuffixes, word.substr(0, cut), [&](const unsigned base, const rel::Run ids) {
        if (!base)
          return;
        for (auto i = ids.first; i < rel::end(ids); ++i) {
          suffixCuts[addons::kAddonIds[i]] |= std::uint32_t{1} << cut;
          suffixes[addons::kAddonIds[i] / 64] |= std::uint64_t{1} << (addons::kAddonIds[i] % 64);
        }
      });
    });
  }

  [[nodiscard]] rel::Run stems(const std::string_view word, const unsigned start, const unsigned length) {
    if (!(walked & (std::uint32_t{1} << start))) {
      walked |= std::uint32_t{1} << start;
      stemCuts[start] = 0;
      two_ended::walkFront(word.substr(start), [&](const unsigned cut, const std::uint32_t index) {
        stemCuts[start] |= std::uint32_t{1} << cut;
        stemAt[start][cut] = two_ended::frontRun(index);
      });
    }
    return (stemCuts[start] & (std::uint32_t{1} << length)) ? stemAt[start][length] : rel::Run{};
  }
};
static_assert(std::is_trivially_copyable_v<Marks>);
} // namespace whitaker::affix_walks
