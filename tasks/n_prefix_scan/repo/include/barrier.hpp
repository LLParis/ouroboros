#pragma once
#include <condition_variable>
#include <cstddef>
#include <mutex>

// Reusable barrier for a fixed number of threads. wait() returns once all
// `count` threads have called it in the current round. The barrier is ready for
// the next round at once: a fast thread may call wait() again before slower
// threads have returned from the previous round, and every round must still
// complete.
class Barrier {
public:
    explicit Barrier(std::size_t count) : count_(count) {}
    void wait();

private:
    std::mutex mu_;
    std::condition_variable cv_;
    std::size_t count_, arrived_ = 0, round_ = 0;
};
