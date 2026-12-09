#pragma once

#include "helpers/fields.hpp"
#include "helpers/name.hpp"
#include "helpers/number.hpp"

#include <cstddef>
#include <string_view>
#include <type_traits>

namespace helpers {

template <typename M, std::size_t max>
M field(const Fields<max>& f, const std::size_t i, const std::string_view where) {
  if constexpr (std::is_enum_v<M>)
    return name<M>(f, i, where);
  else
    return number<M>(f, i, where);
}

} // namespace helpers
