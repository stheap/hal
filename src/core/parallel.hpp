#pragma once
#include "common.hpp"

namespace hal {

// how many cards are uploaded / saved at the same time (writes are kept low)
inline constexpr int PARALLEL = 2;

// downloads only read, so more of them can run at once
inline constexpr int DOWNLOADS = 8;

/// Runs fn(0..n-1) on up to `workers` threads and waits.
/// The first exception stops new work and is rethrown.
void parallelFor(size_t n, int workers, const std::function<void(size_t)>& fn);

}  // namespace hal
