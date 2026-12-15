#pragma once

#include <array>
#include <string>

namespace lines {

struct Record {
  std::array<std::string, 4> stems{};
  std::string part{};
  int which = 0, variant = 0;
  std::string gender{}, kind{}, comparison{}, object{};
  // INFO: age, area, geography, frequency, source: XXXCO
  std::string codes{};
  std::string meaning{};
};

std::string dictionaryForm(const Record& record);

} // namespace lines
