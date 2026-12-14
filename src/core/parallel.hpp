#pragma once
#include "common.hpp"

namespace hal {

// how many cards are downloaded / uploaded / saved at the same time
inline constexpr int PARALLEL = 2;

// downloads only read, so more of them can run at once
inline constexpr int DOWNLOADS = 8;

void parallelFor(size_t n, int workers, const std::function<void(size_t)>& fn);

}  // namespace hal
