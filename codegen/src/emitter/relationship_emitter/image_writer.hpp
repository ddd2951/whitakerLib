#pragma once

namespace emitter {

struct EncodedMeanings;
struct ImageData;
struct ImageFile;

[[nodiscard]] ImageFile encodeImage(const ImageData& imageData, const EncodedMeanings& meanings);

} // namespace emitter
