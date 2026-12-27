#pragma once

#include "card.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Site {

inline constexpr std::size_t kLongestCardName = 32;
inline constexpr std::string_view kDeckForNewCards = "My cards";

struct PlaceInDecks {
  std::uint32_t deck{};
  std::uint32_t card{};
  friend bool operator==(const PlaceInDecks&, const PlaceInDecks&) = default;
};

struct Deck {
  std::string name{};
  std::vector<Card> cards{};
  bool isChanged{};
};

// INFO: A removed deck stays as an empty one, so the others keep their number.
inline bool isRemoved(const Deck& deck) { return deck.name.empty(); }

inline std::string textOf(const Card& card) {
  const std::string_view places = card.rule.wordCount == 2 ? " a b\n" : " a\n";
  return "card " + card.name + std::string{places} + linesOf(card.rule) + "done\n";
}

inline std::string textOf(const Deck& deck) {
  if (isRemoved(deck))
    return {};

  std::string out = "deck " + deck.name + '\n';
  for (const auto& card : deck.cards)
    out += '\n' + textOf(card);
  return out;
}

inline bool isCardName(const std::string_view name) {
  return !name.empty() && name.size() <= kLongestCardName && std::ranges::all_of(name, [](const char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
  });
}

inline bool isDeck(const std::string_view text) { return Sager::after(Sager::lineOf(text, 0), "deck").has_value(); }

struct ReadDeck {
  Deck deck{};
  std::string saidOfLeftOut{};
};

inline std::string whyLeftOut(const std::string_view name, const std::expected<CardRule, WrongLine>& rule) {
  if (!isCardName(name))
    return "as a name has only letters, up to " + std::to_string(kLongestCardName) + '.';
  if (rule)
    return {};
  return rule.error().empty() ? "as nothing is in it." : "as a card cannot have: " + std::string{rule.error()};
}

inline ReadDeck deckIn(const std::string_view text) {
  const auto deckName = Sager::after(Sager::lineOf(text, 0), "deck").value_or("");
  ReadDeck out{.deck = {.name = std::string{deckName.empty() ? "Cards" : deckName}}};

  std::optional<std::string_view> openCard{};
  std::string lines{};
  const auto leaveOut = [&](const std::string_view why) {
    out.saidOfLeftOut += "\nLeft out " + std::string{*openCard} + ", " + std::string{why};
  };
  const auto leaveOutUnclosed = [&] {
    if (openCard)
      leaveOut("as it has no done at its end.");
  };

  Sager::forEachLine(text, [&](const std::string_view line) {
    if (const auto nameAndPlaces = Sager::after(line, "card")) {
      leaveOutUnclosed();
      openCard = Sager::nameAndRest(*nameAndPlaces).name;
      lines.clear();
      return;
    }
    if (!openCard)
      return;
    if (line != "done") {
      lines += std::string{line} + '\n';
      return;
    }

    const auto rule = ruleIn(lines);
    if (const auto why = whyLeftOut(*openCard, rule); why.empty())
      out.deck.cards.push_back({.name = std::string{*openCard}, .rule = *rule});
    else
      leaveOut(why);
    openCard.reset();
  });
  leaveOutUnclosed();
  return out;
}

inline PlaceInDecks putCard(std::vector<Deck>& decks, const std::string_view deckName, Card card) {
  auto deck = std::ranges::find(decks, deckName, &Deck::name);
  if (deck == decks.end())
    deck = decks.insert(decks.end(), Deck{.name = std::string{deckName}});

  deck->cards.push_back(std::move(card));
  deck->isChanged = true;
  return {.deck = std::uint32_t(deck - decks.begin()), .card = std::uint32_t(deck->cards.size() - 1)};
}

// INFO: Decks from others can bring a name that is there already, and then the first one is meant.
inline const Card* cardNamed(const std::span<const Deck> decks, const std::string_view name) {
  const auto hasName = [&](const std::string_view each) { return Sager::isSameIgnoringAsciiCase(each, name); };

  if (const auto* const card = std::ranges::find_if(kSiteCards, hasName, &Card::name); card != std::end(kSiteCards))
    return card;
  for (const auto& deck : decks)
    if (const auto card = std::ranges::find_if(deck.cards, hasName, &Card::name); card != deck.cards.end())
      return &*card;
  return nullptr;
}

inline bool isFoundByName(const std::span<const Deck> decks, const Card& card) {
  return cardNamed(decks, card.name) == &card;
}

} // namespace Site
