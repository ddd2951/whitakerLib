#pragma once

#include <string>

namespace types {

// INFO: A column, with the names that can stand in brackets for it, or what else to say of it.
struct Name {
  std::string name{};
  std::string use{};
  std::string says{};
};

} // namespace types
