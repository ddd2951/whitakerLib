#pragma once

#include <cstdint>
#include <meta>
#include <string_view>

namespace source {

enum class SourceKind : std::uint8_t {
  foundation,
  addition,
  comparison,
};

enum class SourceInputKind : std::uint8_t {
  lines,
  xml,
};

struct Credit {
  const char* source{};
  const char* licence{};
  consteval Credit(const char* sourceFile, const char* licenceFile)
      : source{std::define_static_string(std::string_view{sourceFile})},
        licence{std::define_static_string(std::string_view{licenceFile})} {}
};

struct [[= Credit{"data/source/SOURCE.txt", "data/source/LICENCE.txt"}]] Whitaker {};
struct LandS {};

template <typename Source> struct From {
  const char* path{};
  SourceKind kind{};
  SourceInputKind input{};
  consteval From(const char* file, const SourceKind sourceKind, const SourceInputKind inputKind)
      : path{std::define_static_string(std::string_view{file})}, kind{sourceKind}, input{inputKind} {}
};

} // namespace source
