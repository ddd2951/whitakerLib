#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

namespace Sager {

struct ReadingsAt {
  std::uint16_t firstBlock{};
  std::uint16_t count{};
};

class LiveReadings {
public:
  static constexpr std::size_t kRoom = 0x10000;

  static constexpr std::optional<ReadingsAt> roomAfter(const ReadingsAt before, const std::size_t count) {
    const auto first = before.firstBlock + blocksFor(before.count);
    if (first + blocksFor(count) > kBlocks)
      return std::nullopt;
    return ReadingsAt{.firstBlock = std::uint16_t(first), .count = std::uint16_t(count)};
  }

  constexpr bool isLeft(const ReadingsAt word, const std::size_t reading) const {
    return (blocks[blockOf(word, reading)] & bitOf(reading)) != 0;
  }

  constexpr std::size_t countLeft(const ReadingsAt word) const {
    std::size_t left = 0;
    for (const auto block : std::span{blocks}.subspan(word.firstBlock, blocksFor(word.count)))
      left += std::size_t(std::popcount(block));
    return left;
  }

  constexpr void takeAway(const ReadingsAt word, const std::size_t reading) {
    blocks[blockOf(word, reading)] &= ~bitOf(reading);
  }

  constexpr void giveBack(const ReadingsAt word, const std::size_t reading) {
    blocks[blockOf(word, reading)] |= bitOf(reading);
  }

  constexpr void takeAllAway(const ReadingsAt word) {
    std::fill_n(blocks.begin() + word.firstBlock, blocksFor(word.count), 0);
  }

  constexpr void giveAllBack(const ReadingsAt word) {
    takeAllAway(word);
    for (std::size_t reading = 0; reading < word.count; ++reading)
      giveBack(word, reading);
  }

  constexpr void copyWord(const LiveReadings& from, const ReadingsAt word) {
    std::copy_n(from.blocks.begin() + word.firstBlock, blocksFor(word.count), blocks.begin() + word.firstBlock);
  }

private:
  static constexpr std::size_t kBlockBits = 32;
  static constexpr std::size_t kBlocks = kRoom / kBlockBits;

  static constexpr std::size_t blocksFor(const std::size_t count) { return (count + kBlockBits - 1) / kBlockBits; }
  static constexpr std::size_t blockOf(const ReadingsAt word, const std::size_t reading) {
    return word.firstBlock + reading / kBlockBits;
  }
  static constexpr std::uint32_t bitOf(const std::size_t reading) { return std::uint32_t{1} << (reading % kBlockBits); }

  std::array<std::uint32_t, kBlocks> blocks{};
};

static_assert(std::is_trivially_copyable_v<LiveReadings>);

} // namespace Sager
