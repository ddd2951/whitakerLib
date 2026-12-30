#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Site {

// INFO: What a reader has made, as it was when it was last known to be good. What the page works on is a copy.
class UserStorage {
public:
  // INFO: Empty when there is none.
  std::string_view book(std::uint32_t at) const;

  // INFO: False when the new text would lose something of the reader's, and then the old one stays.
  bool keepBook(std::uint32_t at, std::string_view next);

  // NOTE: Only for when the reader asked for it.
  void removeBook(std::uint32_t at);

private:
  std::vector<std::string> books{};
};

} // namespace Site
