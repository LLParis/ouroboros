#include "barrier.hpp"

void Barrier::wait() {
    std::unique_lock<std::mutex> lock(mu_);
    const std::size_t round = round_;
    if (++arrived_ == count_) {
        arrived_ = 0;
        ++round_;
        cv_.notify_all();
        return;
    }
    cv_.wait(lock, [this, round] { return round_ != round; });
}
