#include "resource_pool.hpp"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <vector>

struct ResourcePool::Impl {
    mutable std::mutex mutex;
    std::condition_variable freed;
    std::size_t capacity = 0;
    std::vector<std::size_t> free_ids;  // ids that are free right now
    std::vector<char> taken;            // taken[id] != 0 while id is acquired
    std::size_t in_use = 0;
    bool closed = false;
    Stats stats;

    // Hands out a free resource. The caller holds the mutex and has checked
    // that one is free.
    std::size_t take() {
        const auto smallest = std::min_element(free_ids.begin(), free_ids.end());
        const std::size_t id = *smallest;
        free_ids.erase(smallest);
        taken[id] = 1;
        ++in_use;
        ++stats.acquired;
        stats.peak_in_use = std::max(stats.peak_in_use, in_use);
        return id;
    }
};

ResourcePool::ResourcePool(std::size_t capacity) {
    if (capacity == 0) throw std::invalid_argument("ResourcePool: capacity must be positive");
    impl_ = std::make_unique<Impl>();
    impl_->capacity = capacity;
    impl_->taken.assign(capacity, 0);
    // Stored in decreasing order, so that the smallest id is at the back.
    for (std::size_t id = capacity; id-- > 0;) impl_->free_ids.push_back(id);
}

ResourcePool::~ResourcePool() = default;

std::optional<std::size_t> ResourcePool::acquire() {
    std::unique_lock<std::mutex> lock(impl_->mutex);
    impl_->freed.wait(lock, [this] { return impl_->closed || !impl_->free_ids.empty(); });
    if (impl_->closed) return std::nullopt;
    return impl_->take();
}

std::optional<std::size_t> ResourcePool::try_acquire() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->closed || impl_->free_ids.empty()) return std::nullopt;
    return impl_->take();
}

std::optional<std::size_t> ResourcePool::acquire_for(std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lock(impl_->mutex);
    const bool ready =
        impl_->freed.wait_for(lock, timeout, [this] { return impl_->closed || !impl_->free_ids.empty(); });
    if (impl_->closed) return std::nullopt;
    if (!ready) {
        ++impl_->stats.timeouts;
        return std::nullopt;
    }
    return impl_->take();
}

void ResourcePool::release(std::size_t id) {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (id >= impl_->capacity || !impl_->taken[id])
            throw std::invalid_argument("ResourcePool: resource is not acquired");
        impl_->taken[id] = 0;
        impl_->free_ids.push_back(id);
        --impl_->in_use;
    }
    impl_->freed.notify_one();
}

void ResourcePool::close() {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->closed = true;
    }
    impl_->freed.notify_all();
}

bool ResourcePool::closed() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->closed;
}

std::size_t ResourcePool::capacity() const { return impl_->capacity; }

std::size_t ResourcePool::available() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->capacity - impl_->in_use;
}

std::size_t ResourcePool::in_use() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->in_use;
}

ResourcePool::Stats ResourcePool::stats() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->stats;
}

