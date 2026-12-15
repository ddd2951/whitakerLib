#pragma once

#include <cstddef>
#include <vector>

namespace storage {

// INFO: Where each record line sits in lines<R>. An entry is linesOf<R> of them in a row.
template <typename R> inline std::vector<std::size_t> records{};

} // namespace storage
