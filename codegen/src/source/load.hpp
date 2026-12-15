#pragma once

#include "error/error.hpp"
#include "source/file.hpp"
#include "storage/lines.hpp"
#include "storage/records.hpp"
#include "util/file_load.hpp"
#include "word/entries.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace source {

template <typename R> void load() {
  static_assert(isCredited<SourceOf<R>>(), "a loaded source needs one Credit: who made it, and its licence");
  static_assert(fromOf<R>().input == SourceInputKind::lines, "load frames lines only");
  using storage::lines;
  using storage::records;
  constexpr std::string_view path = pathOf<R>();
  const std::vector<char> bytes = util::fileLoad(path);
  std::string line{};
  for (const char byte : bytes) {
    if (byte != '\n') {
      line.push_back(byte);
      continue;
    }
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (isRecord(line))
      records<R>.push_back(lines<R>.size());
    lines<R>.push_back(std::move(line));
    line.clear();
  }
  if (!line.empty())
    error::invalid("last line without a terminator", std::string{path} + ":" + std::to_string(lines<R>.size() + 1));
  if (records<R>.size() % word::linesOf<R>() != 0)
    error::invalid(std::to_string(records<R>.size()) + " record lines, not whole entries of " +
                       std::to_string(word::linesOf<R>()),
                   path);
}

} // namespace source
