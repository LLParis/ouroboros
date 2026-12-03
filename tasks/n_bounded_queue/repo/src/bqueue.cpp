#include "bqueue.hpp"

#include <stdexcept>

BoundedQueue::BoundedQueue(std::size_t capacity) : buf_(capacity) {
    if (capacity == 0) throw std::invalid_argument("capacity must be positive");
}

bool BoundedQueue::push(int value) { return push_all({value}); }

bool BoundedQueue::push_all(const std::vector<int>& values) {
    if (values.size() > buf_.size()) throw std::invalid_argument("more values than capacity");
    std::unique_lock<std::mutex> lock(mu_);
    ++waiting_pushes_;
    not_full_.wait(lock, [&] { return closed_ || buf_.size() - count_ >= values.size(); });
    --waiting_pushes_;
    if (closed_) return false;
    const bool was_empty = count_ == 0;
    for (int v : values) {
        buf_[tail_] = v;
        tail_ = (tail_ + 1) & (buf_.size() - 1);
        ++count_;
    }
    if (was_empty) not_empty_.notify_one();
    return true;
}

std::optional<int> BoundedQueue::pop() {
    std::unique_lock<std::mutex> lock(mu_);
    ++waiting_pops_;
    not_empty_.wait(lock, [&] { return closed_ || count_ > 0; });
    --waiting_pops_;
    if (closed_) return std::nullopt;
    const int v = buf_[head_];
    head_ = (head_ + 1) & (buf_.size() - 1);
    --count_;
    not_full_.notify_all();
    return v;
}

void BoundedQueue::close() {
    {
        std::lock_guard<std::mutex> lock(mu_);
        closed_ = true;
    }
    not_empty_.notify_all();
}

std::size_t BoundedQueue::size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return count_;
}

std::size_t BoundedQueue::waiting_pops() const {
    std::lock_guard<std::mutex> lock(mu_);
    return waiting_pops_;
}

std::size_t BoundedQueue::waiting_pushes() const {
    std::lock_guard<std::mutex> lock(mu_);
    return waiting_pushes_;
}
