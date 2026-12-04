#include "ready_queue.hpp"

#include <algorithm>
#include <stdexcept>

void ReadyQueue::push(std::size_t id) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) throw std::logic_error("ReadyQueue: push after close");
        items_.push_back(id);
    }
    cv_.notify_one();
}

std::optional<std::size_t> ReadyQueue::pop() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [this] { return closed_ || !items_.empty(); });
    if (items_.empty()) return std::nullopt;
    const auto smallest = std::min_element(items_.begin(), items_.end());
    const std::size_t id = *smallest;
    items_.erase(smallest);
    return id;
}

void ReadyQueue::close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    cv_.notify_all();
}

