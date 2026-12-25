#include "readings/format.hpp"
#include "util/file_write.hpp"

#include <iostream>
#include <string_view>

int main(const int argc, char** const argv) {
  const std::string_view mode = argc == 2 ? argv[1] : "";
  if (mode != "--check" && mode != "--write")
    return 2;
  constexpr const char* path = "include/latin_generated.hpp";
  if (mode == "--write")
    return util::fileWrite(path, reading_format::kText) ? 0 : 1;
  if (util::fileCurrent(path, reading_format::kText))
    return 0;
  std::cerr << path << " is stale: build write_reading_format\n";
  return 1;
}
