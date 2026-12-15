#pragma once

#include "source/file.hpp"
#include "source/source.hpp"

#include <string>

namespace helpers {

template <typename R> std::string where(const word::Row<R> entry) {
  return std::string{source::pathOf<R>()} + ":" + std::to_string(source::lineNumber(entry));
}

} // namespace helpers
