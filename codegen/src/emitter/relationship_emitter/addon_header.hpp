#pragma once

#include <string>

namespace emitter {

struct ImageData;

[[nodiscard]] std::string addonHeader(const ImageData& image);

} // namespace emitter
