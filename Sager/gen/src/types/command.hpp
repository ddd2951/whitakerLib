#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace types {

// INFO: How a person writes it in the line, the call that finds it there, and what the command is given. A text needs
//  no finding, and what doesn't come from the line is not written either.
struct Argument {
  std::string written{};
  std::string find{};
  std::string give{};
};

struct Command {
  std::string_view name{};
  std::string use{};
  std::string says{};
  std::vector<Argument> arguments{};
  // INFO: Whether it changes the World of the open sentence, and so is a line in the history.
  bool changesWorld{};
};

} // namespace types
