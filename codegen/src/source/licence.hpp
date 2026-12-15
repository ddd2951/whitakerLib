#pragma once

#include "types/source_types.hpp"
#include "util/file_load.hpp"
#include "util/reflect_util.hpp"

#include <meta>
#include <string>
#include <string_view>
#include <vector>

namespace source {

template <typename S> std::string licence() {
  constexpr Credit credit = util::onlyTag<Credit>(^^S);
  const std::vector<char> from = util::fileLoad(std::string_view{credit.source});
  const std::vector<char> terms = util::fileLoad(std::string_view{credit.licence});
  return std::string{from.begin(), from.end()} + "\n" + std::string{terms.begin(), terms.end()};
}

} // namespace source
