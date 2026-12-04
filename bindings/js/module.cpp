// INFO: The JavaScript module: the helper the generated code uses, and the generated code.
#include <whitaker.hpp>

#include <emscripten/bind.h>

#include <string>
#include <utility>

namespace {

using emscripten::class_;
using emscripten::function;
using emscripten::optional_override;
using emscripten::val;

[[nodiscard]] val text(const char* const value) { return value != nullptr ? val(std::string(value)) : val::null(); }

#include "whitaker_generated.inc"

} // namespace
