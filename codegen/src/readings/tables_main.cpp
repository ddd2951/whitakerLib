#include "readings/tables.hpp"
#include "emitter/image_file.hpp"
#include "emitter/relationship_emitter/addon_header.hpp"
#include "execution_steps/run.hpp"
#include "storage/encoded_image.hpp"
#include "storage/image.hpp"
#include "util/file_write.hpp"
#include <iostream>
#include <span>
#include <string_view>
int main(const int argc, char** const argv) {
  const std::string_view mode = argc == 2 ? argv[1] : "";
  if (mode != "--check" && mode != "--write")
    return 2;
  runner::run<^^execution_steps::dictline, ^^execution_steps::inflects, ^^execution_steps::uniques,
              ^^execution_steps::addons>();
  runner::run<^^execution_steps::candidates, ^^execution_steps::expansion, ^^execution_steps::image_data,
              ^^execution_steps::lookup_tables, ^^execution_steps::finish_image_data>();
  constexpr const char* path = "src/search/two_ended_bounds.hpp";
  const auto& data = storage::image;
  if (mode == "--write")
    return util::fileWrite(path, data.twoEnded.metadata) ? 0 : 1;
  if (!util::fileCurrent(path, data.twoEnded.metadata)) {
    std::cerr << path << " is stale: build write_two_ended\n";
    return 1;
  }
  if (!util::fileCurrent("generated/addons.h", emitter::addonHeader(data))) {
    std::cerr << "generated/addons.h is stale: build image\n";
    return 1;
  }
  runner::run<^^execution_steps::encoding>();
  if (!util::fileCurrent("data/whitaker.dat", std::as_bytes(std::span(storage::encodedImage.bytes)))) {
    std::cerr << "data/whitaker.dat is stale: build image\n";
    return 1;
  }
}
