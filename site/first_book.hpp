#pragma once

#include <string_view>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wc++26-extensions"
#endif

namespace Site {

// NOTE: Under the licence named at its top, CC BY-SA 4.0, not that of the code.
inline constexpr unsigned char kGallicWar[] = {
#embed "gallic_war.book"
};
inline const std::string_view kFirstBook{reinterpret_cast<const char*>(kGallicWar), sizeof kGallicWar};

} // namespace Site

#if defined(__clang__)
#pragma clang diagnostic pop
#else
#pragma GCC diagnostic pop
#endif
