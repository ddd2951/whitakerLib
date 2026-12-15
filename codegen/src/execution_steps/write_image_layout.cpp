#include "execution_steps/steps.hpp"

#include "src/search/image.hpp"
#include "src/search/relationship_schema.hpp"
#include "storage/image_destination.hpp"
#include "util/file_write.hpp"

#include <cstdint>
#include <cstdlib>
#include <format>
#include <iterator>
#include <string>

namespace rel = whitaker::relationship;

// NOTE: #embed takes its offsets and limits from the preprocessor alone, so the library reads the image's directory
//  from this header; embedded_image.cpp checks it against the image.
void execution_steps::image_file::writeImageLayout() {
  const rel::DirectoryEntry& strings = rel::sectionOf(*rel::sImage, rel::Section::Strings);
  std::string text = std::format("// INFO: Written by gen with {}.\n"
                                 "#pragma once\n"
                                 "#define WHITAKER_IMAGE_STRINGS_AT {}\n"
                                 "#define WHITAKER_IMAGE_STRINGS_BYTES {}\n"
                                 "#define WHITAKER_IMAGE_DIRECTORY",
                                 storage::destination.filename().string(), strings.offset, strings.bytes);
  for (std::uint32_t section = 0; section < rel::kSectionCount; ++section) {
    const rel::DirectoryEntry& entry = rel::sectionOf(*rel::sImage, rel::Section{section});
    std::format_to(std::back_inserter(text), " {{{}u, {}u, {}u}},", entry.offset, entry.bytes, entry.count);
  }
  text += '\n';
  const auto path = storage::destination.parent_path() / "image_layout.h";
  if (!util::fileWrite(path, text))
    std::exit(1);
}
