#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace Sager {

// TODO: std::inplace_vector could be nice here.
template <std::size_t Most> class ShortList {
public:
  constexpr bool add(const std::uint32_t number) {
    if (count == Most)
      return false;
    numbers[count++] = number;
    return true;
  }

  constexpr std::size_t size() const { return count; }
  constexpr bool empty() const { return count == 0; }

  constexpr const std::uint32_t* begin() const { return numbers.data(); }
  constexpr const std::uint32_t* end() const { return numbers.data() + count; }

  constexpr std::uint32_t operator[](const std::size_t at) const { return numbers[at]; }
  constexpr std::uint32_t back() const { return numbers[count - 1u]; }

private:
  std::array<std::uint32_t, Most> numbers{};
  std::uint16_t count{};
};

} // namespace Sager
