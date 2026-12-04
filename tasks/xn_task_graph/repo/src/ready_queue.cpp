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
    const std::size_t id = items_.back();
    items_.pop_back();
    return id;
}

void ReadyQueue::close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    cv_.notify_all();
}

