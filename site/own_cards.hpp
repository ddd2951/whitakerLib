#pragma once

#include "deck.hpp"
#include "making.hpp"
#include "solve.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace Site {

inline void addDeck(Screen& screen, ReadDeck read) {
  auto& [deck, saidOfLeftOut] = read;
  screen.menu = Menu::decks;

  const auto isSame = [&](const Deck& other) { return other.name == deck.name && other.cards == deck.cards; };
  const bool hasNoCards = deck.cards.empty();
  if (hasNoCards || std::ranges::any_of(screen.decks, isSame)) {
    screen.fileNotice = (hasNoCards ? "There are no cards in it." : "You have that deck already.") + saidOfLeftOut;
    return;
  }

  screen.fileNotice = saidOfLeftOut.empty() ? "" : "Added " + deck.name + '.' + saidOfLeftOut;
  deck.isChanged = true;
  screen.decks.push_back(std::move(deck));
  refresh(screen);
}

inline Deck deckToDownload(const Screen& screen, const std::uint32_t at, const std::uint32_t card) {
  if (at >= screen.decks.size())
    return {};

  const auto& deck = screen.decks[at];
  if (card == kNone)
    return deck;
  if (card >= deck.cards.size())
    return {};

  const auto& only = deck.cards[card];
  return {.name = only.name, .cards = {only}};
}

inline void updateSavedAt(Making& making, const PlaceInDecks removed) {
  auto& savedAt = making.savedAt;
  if (!savedAt || savedAt->deck != removed.deck)
    return;

  const bool isTakenAway = removed.card == kNone || removed.card == savedAt->card;
  if (isTakenAway)
    savedAt.reset();
  else if (removed.card < savedAt->card)
    --savedAt->card;
}

inline void removeCards(Screen& screen, const std::uint32_t at, const std::uint32_t card) {
  if (at >= screen.decks.size())
    return;
  if (screen.making)
    updateSavedAt(*screen.making, {.deck = at, .card = card});

  auto& deck = screen.decks[at];
  if (card < deck.cards.size())
    deck.cards.erase(deck.cards.begin() + card);

  const bool isDeckGone = card == kNone || deck.cards.empty();
  if (isDeckGone)
    deck = {};
  deck.isChanged = true;

  screen.held = {};
  refresh(screen);
}

inline void openCardWindow(Screen& screen, Making making) {
  if (screen.making && isChanged(*screen.making)) {
    screen.making->said = "Save this card first, or close it.";
    return;
  }

  screen.making = std::move(making);
  screen.menu = Menu::none;
  findPlaces(screen);
}

// INFO: A card of the site can only be saved under a name of its own.
inline void changeSiteCard(Screen& screen, const std::uint32_t card) {
  if (card < std::size(kSiteCards))
    openCardWindow(screen, {.card = {.name = kSiteCards[card].name, .rule = kSiteCards[card].rule}});
}

inline void changeCard(Screen& screen, const std::uint32_t at, const std::uint32_t card) {
  if (at == kNone) {
    changeSiteCard(screen, card);
    return;
  }
  if (at >= screen.decks.size() || card >= screen.decks[at].cards.size())
    return;

  const auto& deck = screen.decks[at];
  openCardWindow(screen,
                 {.card = deck.cards[card], .deck = deck.name, .savedAt = PlaceInDecks{.deck = at, .card = card}});
}

inline bool isNameTaken(const Screen& screen, const std::string_view name, const std::optional<PlaceInDecks> ownPlace) {
  const auto hasName = [&](const Card& card) { return Sager::isSameIgnoringAsciiCase(card.name, name); };
  if (std::ranges::any_of(kSiteCards, hasName))
    return true;

  for (std::uint32_t deck = 0; deck < screen.decks.size(); ++deck)
    for (std::uint32_t card = 0; card < screen.decks[deck].cards.size(); ++card) {
      const bool isItself = ownPlace == PlaceInDecks{.deck = deck, .card = card};
      if (!isItself && hasName(screen.decks[deck].cards[card]))
        return true;
    }
  return false;
}

inline std::string whyNotSaved(const Screen& screen, const Card& card, const std::optional<PlaceInDecks> ownPlace) {
  if (!isCardName(card.name))
    return "It needs a name of letters only, up to " + std::to_string(kLongestCardName) + ".";
  if (isNameTaken(screen, card.name, ownPlace))
    return "Another card has that name.";
  return isEmpty(card.rule) ? "There is nothing in it yet." : "";
}

inline void saveCard(Screen& screen, const bool isCopy) {
  auto& making = *screen.making;
  const auto from = isCopy ? std::nullopt : making.savedAt;
  making.said = whyNotSaved(screen, making.card, from);
  if (!making.said.empty())
    return;

  const bool isMoved = from && screen.decks[from->deck].name != making.deck;
  if (from && !isMoved) {
    auto& deck = screen.decks[from->deck];
    deck.cards[from->card] = making.card;
    deck.isChanged = true;
  } else
    making.savedAt = putCard(screen.decks, making.deck, making.card);

  making.unchanged = making.card;
  making.unchangedDeck = making.deck;
  making.said = "Saved in " + making.deck + ".";

  if (isMoved)
    removeCards(screen, from->deck, from->card);
  else
    refresh(screen);
}

} // namespace Site
