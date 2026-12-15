// INFO: Stage 1 of gen. Counts WORDS' four files by their schemes' rules and writes include/word_source_config.hpp.
#include "schemes/whitaker/addons_rules.hpp"
#include "schemes/whitaker/dictline_rules.hpp"
#include "schemes/whitaker/inflects_rules.hpp"
#include "schemes/whitaker/uniques_rules.hpp"
#include "util/file_load.hpp"
#include "util/file_write.hpp"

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

namespace scheme = source::scheme;

constexpr std::string_view kOutput{"include/word_source_config.hpp"};

struct Count {
  std::size_t lines{};
  std::size_t records{};
};
static_assert(std::is_trivially_copyable_v<Count>);

// clang-format off
template <std::meta::info file> constexpr bool kHasComments = requires { [:file:] ::kCommentMarker; };
// clang-format on

consteval std::string capitalized(const std::string_view identifier) {
  std::string name{identifier};
  name.front() = static_cast<char>(name.front() - 'a' + 'A');
  return name;
}

template <std::meta::info file>
constexpr std::string_view kName{std::define_static_string(capitalized(std::meta::identifier_of(file)))};
static_assert(kName<^^scheme::dictline> == "Dictline");

// NOTE: Frames lines as helpers::read and helpers::index do. Gen refuses any count they disagree with.
template <std::meta::info file> bool isRecord(std::string_view line) {
  if (line.ends_with('\r'))
    line.remove_suffix(1);
  if constexpr (kHasComments<file>) {
    const std::size_t content = line.find_first_not_of([:file:] ::kWhitespace);
    return content != std::string_view::npos && !line.substr(content).starts_with([:file:] ::kCommentMarker);
  }
  return true;
}

// NOTE: The text ends in a newline, so split's last, empty piece is not a line.
template <std::meta::info file> Count count(const std::string_view text) {
  const auto lines = static_cast<std::size_t>(std::ranges::count(text, '\n'));
  auto pieces = text | std::views::split('\n') | std::views::take(lines) |
                std::views::transform([](const auto piece) { return std::string_view{piece}; });
  const auto records = std::ranges::count_if(pieces, [](const std::string_view line) { return isRecord<file>(line); });
  return {.lines = lines, .records = static_cast<std::size_t>(records)};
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

template <std::meta::info file> std::expected<std::string, std::string> block() {
  constexpr std::string_view path = [:file:] ::kPath;
  constexpr std::size_t linesPerEntry = [:file:] ::kLinesPerEntry;
  const std::vector<char> bytes = util::fileLoad(path);
  const std::string_view text{bytes.data(), bytes.size()};
  if (!text.empty() && !text.ends_with('\n'))
    return std::unexpected{std::format("{}: last line without a terminator", path)};
  const Count found = count<file>(text);
  if (found.records % linesPerEntry != 0)
    return std::unexpected{
        std::format("{}: {} record lines, not whole entries of {}", path, found.records, linesPerEntry)};

  std::string out = constant(kName<file>, "Entries", found.records / linesPerEntry);
  if constexpr (kHasComments<file>)
    out += constant(kName<file>, "Lines", found.lines);
  return out;
}

} // namespace

int main() {
  std::string text{"#pragma once\n\n#include <cstddef>\n\n"
                   "// INFO: Written by codegen/stages/source_index from WORDS' four files in data/source/.\n"
                   "namespace whitaker::word_source {\n"};
  template for (constexpr std::meta::info file :
                std::array{^^scheme::dictline, ^^scheme::uniques, ^^scheme::inflects, ^^scheme::addons}) {
    const std::expected<std::string, std::string> counts = block<file>();
    if (!counts) {
      std::println(stderr, "{}", counts.error());
      return 1;
    }
    text += "\n" + *counts;
  }
  text += "\n} // namespace whitaker::word_source\n";
  return util::fileWrite(kOutput, text) ? 0 : 1;
}
