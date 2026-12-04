#include "job_queue.hpp"

#include <stdexcept>

void JobQueue::push(Job job) {
    std::lock_guard<std::mutex> lock(mu_);
    if (closed_) throw std::logic_error("push on a closed queue");
    jobs_.push_back(job);
    cv_.notify_one();
}

bool JobQueue::pop(Job& out) {
    std::unique_lock<std::mutex> lock(mu_);
    cv_.wait(lock, [this] { return closed_ || !jobs_.empty(); });
    if (jobs_.empty()) return false;
    out = jobs_.front();
    jobs_.pop_front();
    return true;
}

void JobQueue::close() {
    std::lock_guard<std::mutex> lock(mu_);
    closed_ = true;
    cv_.notify_all();
}
