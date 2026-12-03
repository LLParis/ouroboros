#include "barrier.hpp"

void Barrier::wait() {
    std::unique_lock<std::mutex> lock(mu_);
    if (++arrived_ == count_) {
        arrived_ = 0;
        ++round_;
        cv_.notify_all();
        return;
    }
    cv_.wait(lock, [this] { return arrived_ == 0; });
}
