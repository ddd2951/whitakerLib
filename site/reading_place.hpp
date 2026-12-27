#pragma once

#include "page_nodes.hpp"

#include <cstdint>
#include <unordered_map>

namespace Site {

struct ReadingPlace {
  Place top{.sentence = kNone};
  float pixelsAboveTop{};
  Place open{.sentence = kNone};
};

using PlaceInBooks = std::unordered_map<std::uint32_t, ReadingPlace>;

inline void leaveAt(PlaceInBooks& places, const std::uint32_t book, const ReadingPlace& place) { places[book] = place; }

inline ReadingPlace placeInBook(const PlaceInBooks& places, const std::uint32_t book) {
  const auto found = places.find(book);
  return found == places.end() ? ReadingPlace{} : found->second;
}

} // namespace Site
