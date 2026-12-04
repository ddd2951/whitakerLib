// INFO: Writes (--write) or checks (--check) what is generated from whitaker.hpp's tags: schemes/ and web.hpp. Runs
//  from the repository root.
#include "bindings/schemes/c.hpp"
#include "bindings/schemes/js.hpp"
#include "bindings/schemes/python.hpp"
#include "bindings/web.hpp"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

namespace {

[[nodiscard]] bool writeFile(const char* const path, const std::string_view text) {
  std::FILE* const file = std::fopen(path, "wb");
  if (file == nullptr) {
    std::perror(path);
    return false;
  }
  const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size();
  if (std::fclose(file) != 0 || !written) {
    std::perror(path);
    return false;
  }
  return true;
}

[[nodiscard]] bool current(const char* const path, const std::string_view text) {
  std::ifstream file(path, std::ios::binary);
  const std::string written{std::istreambuf_iterator<char>(file), {}};
  if (written == text)
    return true;
  std::cerr << path << " is stale: it differs from what whitaker.hpp's tags generate\n";
  return false;
}

} // namespace

int main(const int argc, char** const argv) {
  if (argc != 2 || (std::string_view(argv[1]) != "--write" && std::string_view(argv[1]) != "--check")) {
    std::cerr << "bindings: needs one option, --write or --check\n";
    return 2;
  }
  const bool write = std::string_view(argv[1]) == "--write";
  bool ok = true;
  const std::span<const bindings::Output> schemes[] = {bindings::python::kOutputs, bindings::c::kOutputs,
                                                       bindings::js::kOutputs, bindings::web::kOutputs};
  for (const auto outputs : schemes)
    for (const bindings::Output& output : outputs)
      ok &= write ? writeFile(output.path, output.text) : current(output.path, output.text);
  return ok ? 0 : 1;
}
