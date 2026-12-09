#include "util/file_write.hpp"

#include <algorithm>
#include <fstream>
#include <ios>
#include <iostream>
#include <iterator>
#include <string>

namespace util {

bool fileCurrent(const std::filesystem::path& path, const std::span<const std::byte> bytes) {
  std::ifstream file{path, std::ios::binary};
  if (!file)
    return false;
  const std::string held{std::istreambuf_iterator<char>(file), {}};
  return std::ranges::equal(std::as_bytes(std::span(held)), bytes);
}

bool fileCurrent(const std::filesystem::path& path, const std::string_view text) {
  return fileCurrent(path, std::as_bytes(std::span(text)));
}

bool fileWrite(const std::filesystem::path& path, const std::string_view text) {
  if (fileCurrent(path, text))
    return true;
  std::ofstream output{path, std::ios::binary};
  output.write(text.data(), static_cast<std::streamsize>(text.size()));
  output.close();
  if (output)
    return true;
  std::cerr << path.string() << ": cannot be written\n";
  return false;
}

} // namespace util
