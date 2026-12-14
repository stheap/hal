/**
 * @file core/parallel.cpp
 * @brief A small parallel for-loop.
 */
#include "common.hpp"
#include "core/parallel.hpp"

namespace hal {

// runs fn(0..n-1) on up to `workers` threads. The first exception stops new work
// from being picked up, and is rethrown once every running task has finished.
void parallelFor(size_t n, int workers, const std::function<void(size_t)>& fn) {
    if (n == 0) return;
    std::atomic<size_t> next{0};
    std::atomic<bool> failed{false};
    std::exception_ptr err;
    std::mutex em;
    auto work = [&] {
        for (;;) {
            if (failed) return;
            size_t i = next++;
            if (i >= n) return;
            try { fn(i); }
            catch (...) {
                std::lock_guard<std::mutex> lk(em);
                if (!err) err = std::current_exception();
                failed = true;
                return;
            }
        }
    };
    int w = std::max(1, std::min<int>(workers, (int)n));
    std::vector<std::thread> ts;
    for (int k = 1; k < w; k++) ts.emplace_back(work);
    work();
    for (auto& t : ts) t.join();
    if (err) std::rethrow_exception(err);
}

}  // namespace hal
