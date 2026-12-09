#pragma once

#include <cstddef>

// HACK: This is only here short term, for the transition period over to the rewritten beginning of codegen.
namespace whitaker::word_source {

inline constexpr std::size_t kDictlineEntries{39'337};
inline constexpr std::size_t kUniquesEntries{79};

inline constexpr std::size_t kInflectsEntries{1'797};
inline constexpr std::size_t kInflectsLines{3'228};

inline constexpr std::size_t kAddonsEntries{343};
inline constexpr std::size_t kAddonsLines{1'200};

} // namespace whitaker::word_source
