#pragma once

#include "deck.hpp"
#include "page_nodes.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Site {

struct Making {
  Card card{.rule = {.wordCount = 1}};
  Card unchanged{card};
  std::string deck{kDeckForNewCards};
  std::string unchangedDeck{deck};
  std::optional<PlaceInDecks> savedAt{};

  std::optional<std::uint32_t> pickedPart{};
  std::optional<Slot> liftedFrom{};

  std::string said{};
  bool isAskingToClose{};

  std::size_t placesInSentence{};
  std::vector<bool> fitsWord{};
};

inline bool canTake(const Slot slot, const std::uint32_t part) {
  const bool isMatchPart = part >= kFirstMatchPart && part < kPartCount;
  return slot == Slot::both ? isMatchPart : part < kFirstMatchPart;
}

inline bool isChanged(const Making& making) {
  return making.card != making.unchanged || making.deck != making.unchangedDeck;
}

inline bool isEmpty(const CardRule& rule) { return linesOf(rule).empty(); }

inline auto& roleAt(auto& rule, const Slot slot) { return rule.roles[slot == Slot::a ? 0 : 1]; }

inline std::uint16_t& columnOf(Sager::Columns& role, const std::uint32_t part) {
  return role[std::size_t(Sager::kValues[part].field)];
}

inline void putPart(CardRule& rule, const Slot slot, const std::uint32_t part) {
  if (!canTake(slot, part))
    return;

  if (slot == Slot::both)
    rule.match.same |= matchBit(part);
  else {
    auto& column = columnOf(roleAt(rule, slot), part);
    const auto bit = Sager::kValues[part].bit;
    const bool isFirstOfField = column == 0;
    const bool isAmongNots = !isFirstOfField && (column & Sager::kAny) == 0;

    if (isFirstOfField)
      column = std::uint16_t(~bit);
    else if (isAmongNots)
      column |= bit;
    else
      column &= std::uint16_t(~bit);
  }
  countWords(rule);
}

inline void takePart(CardRule& rule, const Slot slot, const std::uint32_t part) {
  if (!canTake(slot, part))
    return;

  if (slot == Slot::both)
    rule.match.same &= std::uint16_t(~matchBit(part));
  else {
    auto& column = columnOf(roleAt(rule, slot), part);
    const auto bit = Sager::kValues[part].bit;
    const bool isAmongNots = (column & Sager::kAny) == 0;

    if (isAmongNots)
      column &= std::uint16_t(~bit);
    else
      column |= bit;
    const bool isNoneLeft = column == 0xffff;
    if (isNoneLeft)
      column = 0;
  }
  countWords(rule);
}

// INFO: Turns the whole field, as !nominative next to genitive would say nothing.
inline void turnPart(CardRule& rule, const Slot slot, const std::uint32_t part) {
  if (slot == Slot::both || !canTake(slot, part))
    return;
  auto& column = columnOf(roleAt(rule, slot), part);
  if (column != 0)
    column = std::uint16_t(~column);
}

inline void putPicked(Making& making, const Slot slot) {
  const auto part = std::exchange(making.pickedPart, std::nullopt);
  const auto from = std::exchange(making.liftedFrom, std::nullopt);
  if (!part || !canTake(slot, *part) || from == slot)
    return;

  auto& rule = making.card.rule;
  const RolePart asNot{.value = *part, .isNot = true};
  const bool wasNot = from && std::ranges::contains(partsOf(roleAt(rule, *from)), asNot);
  if (from)
    takePart(rule, *from, *part);
  putPart(rule, slot, *part);

  // INFO: Next to a name it has to become a name too, as a field is all names or all nots.
  const auto isOnlyName = [&] {
    return columnOf(roleAt(rule, slot), *part) == std::uint16_t(~Sager::kValues[*part].bit);
  };
  if (wasNot && isOnlyName())
    turnPart(rule, slot, *part);
}

} // namespace Site
