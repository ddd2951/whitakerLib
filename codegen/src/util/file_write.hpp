#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <string_view>

// INFO: Writes only changed text, so an unchanged file keeps its time and nothing rebuilds.
namespace util {

[[nodiscard]] bool fileCurrent(const std::filesystem::path& path, std::span<const std::byte> bytes);
[[nodiscard]] bool fileCurrent(const std::filesystem::path& path, std::string_view text);
[[nodiscard]] bool fileWrite(const std::filesystem::path& path, std::string_view text);

} // namespace util
