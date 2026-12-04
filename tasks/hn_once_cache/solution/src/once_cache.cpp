#include "once_cache.hpp"

#include <stdexcept>

namespace {

// Releases a held lock for the lifetime of this object.
struct Unlocked {
    std::unique_lock<std::mutex>& lock;
    explicit Unlocked(std::unique_lock<std::mutex>& held) : lock(held) { lock.unlock(); }
    ~Unlocked() { lock.lock(); }
};

}  // namespace

OnceCache::OnceCache(std::size_t capacity, Compute compute) : capacity_(capacity), compute_(std::move(compute)) {
    if (capacity_ == 0 || !compute_) throw std::invalid_argument("cache needs a capacity and a function");
}

double OnceCache::get(int key) {
    std::unique_lock<std::mutex> lock(mu_);
    auto cached = values_.find(key);
    if (cached != values_.end()) {
        ++stats_.hits;
        lru_.touch(key);
        return cached->second;
    }
    auto flying = flights_.find(key);
    if (flying != flights_.end()) {
        const std::shared_ptr<Flight> theirs = flying->second;
        double value = 0.0;
        {
            Unlocked open(lock);
            value = theirs->wait();
        }
        ++stats_.hits;
        return value;
    }
    const std::shared_ptr<Flight> mine = std::make_shared<Flight>();
    flights_[key] = mine;
    ++stats_.misses;
    double value = 0.0;
    try {
        Unlocked open(lock);
        value = compute_(key);
    } catch (...) {
        flights_.erase(key);
        mine->fail(std::current_exception());
        throw;
    }
    flights_.erase(key);
    values_[key] = value;
    lru_.touch(key);
    while (values_.size() > capacity_) {
        const int victim = lru_.oldest();
        lru_.erase(victim);
        values_.erase(victim);
        ++stats_.evictions;
    }
    mine->fulfil(value);
    return value;
}

bool OnceCache::invalidate(int key) {
    std::lock_guard<std::mutex> lock(mu_);
    if (values_.erase(key) == 0) return false;
    lru_.erase(key);
    return true;
}

bool OnceCache::contains(int key) const {
    std::lock_guard<std::mutex> lock(mu_);
    return values_.count(key) != 0;
}

std::size_t OnceCache::size() const {
    std::lock_guard<std::mutex> lock(mu_);
    return values_.size();
}

CacheStats OnceCache::stats() const {
    std::lock_guard<std::mutex> lock(mu_);
    return stats_;
}
