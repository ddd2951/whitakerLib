// INFO: Stage 1 of gen. Counts WORDS' four files as source::load frames them, for
//  include/word_source_config.hpp, which is written (--write) or compared (--check).
#include "source/file.hpp"
#include "util/file_load.hpp"
#include "util/file_write.hpp"
#include "word/entries.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <format>
#include <meta>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

constexpr std::string_view kOutput{"include/word_source_config.hpp"};

consteval std::string_view withoutEntry(std::string_view identifier) {
  identifier.remove_suffix(std::string_view{"Entry"}.size());
  return identifier;
}

template <typename R>
constexpr std::string_view kName{std::define_static_string(withoutEntry(std::meta::identifier_of(^^R)))};
static_assert(kName<word::DictlineEntry> == "Dictline");

// NOTE: The text ends in a newline, so split's last, empty piece is not a line.
std::size_t recordLines(const std::string_view text) {
  const auto lines = static_cast<std::size_t>(std::ranges::count(text, '\n'));
  auto pieces = text | std::views::split('\n') | std::views::take(lines) |
                std::views::transform([](const auto piece) { return std::string_view{piece}; });
  return static_cast<std::size_t>(std::ranges::count_if(pieces, source::isRecord));
}

std::string grouped(const std::size_t n) {
  std::string digits = std::to_string(n);
  for (std::size_t at = digits.size(); at > 3; at -= 3)
    digits.insert(at - 3, 1, '\'');
  return digits;
}

std::string constant(const std::string_view name, const std::string_view what, const std::size_t value) {
  return std::format("inline constexpr std::size_t k{}{}{{{}}};\n", name, what, grouped(value));
}

template <typename R> std::expected<std::string, std::string> block() {
  constexpr std::string_view path = source::pathOf<R>();
  constexpr std::size_t linesPerEntry = word::linesOf<R>();
  const std::vector<char> bytes = util::fileLoad(path);
  const std::string_view text{bytes.data(), bytes.size()};
  if (!text.empty() && !text.ends_with('\n'))
    return std::unexpected{std::format("{}: last line without a terminator", path)};
  const std::size_t records = recordLines(text);
  if (records % linesPerEntry != 0)
    return std::unexpected{std::format("{}: {} record lines, not whole entries of {}", path, records, linesPerEntry)};
  return constant(kName<R>, "Entries", records / linesPerEntry);
}

} // namespace

int main(const int argc, char** const argv) {
  const std::string_view mode = argc == 2 ? argv[1] : "";
  if (mode != "--check" && mode != "--write")
    return 2;
  std::string text{"#pragma once\n\n#include <cstddef>\n\n"
                   "// INFO: Written by codegen/stages/source_index from WORDS' four files in data/source/.\n"
                   "namespace whitaker::word_source {\n"};
  template for (constexpr std::meta::info type :
                std::array{^^word::DictlineEntry, ^^word::UniquesEntry, ^^word::InflectsEntry, ^^word::AddonsEntry}) {
    // clang-format off
    const std::expected<std::string, std::string> counts = block<typename [:type:]>();
    // clang-format on
    if (!counts) {
      std::println(stderr, "{}", counts.error());
      return 1;
    }
    text += "\n" + *counts;
  }
  text += "\n} // namespace whitaker::word_source\n";
  if (mode == "--write")
    return util::fileWrite(kOutput, text) ? 0 : 1;
  if (util::fileCurrent(kOutput, text))
    return 0;
  std::println(stderr, "{} is stale: build write_source_index", kOutput);
  return 1;
}
