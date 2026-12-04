#pragma once
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <mutex>

#include "flight.hpp"
#include "lru_index.hpp"

struct CacheStats {
    std::size_t hits = 0;       // gets that returned a value without starting a computation
    std::size_t misses = 0;     // computations started
    std::size_t evictions = 0;  // values dropped to make room
};

// A thread-safe cache in front of an expensive function compute(key).
//
// Guarantees, for any number of threads calling any methods:
//  1. get(key) returns compute(key). While a value for key is cached, or a
//     computation for key is in progress, no second computation for that
//     key is started: later callers wait for the one in progress and all
//     receive its result. Such a caller counts as a hit once it has its
//     value; the caller that started the computation counts as a miss.
//  2. Computations for different keys run at the same time: compute is never
//     called while the cache blocks other keys.
//  3. Failure. If compute throws, the caller that ran it and every caller
//     waiting for it get that exception. Nothing is cached, and the next
//     get(key) starts a fresh computation (another miss).
//  4. Capacity. At most `capacity` finished values are kept. When a new
//     value makes it one too many, the least recently used value is dropped
//     (an eviction). "Used" means stored by a computation or returned by
//     get from the cache; contains() and size() do not count as use.
//     Computations in progress are not values: they are never dropped and
//     do not count towards the capacity.
//  5. invalidate(key) drops the cached value of that key only, if there is
//     one, and reports whether it did. It is not an eviction and leaves the
//     recency order of the other keys alone.
//  6. stats(), size() and contains() may be called from any thread at any
//     time.
class OnceCache {
public:
    using Compute = std::function<double(int)>;

    // Throws std::invalid_argument if capacity is 0 or compute is empty.
    OnceCache(std::size_t capacity, Compute compute);

    double get(int key);
    bool invalidate(int key);
    bool contains(int key) const;
    std::size_t size() const;
    CacheStats stats() const;

private:
    const std::size_t capacity_;
    Compute compute_;
    mutable std::mutex mu_;
    std::map<int, double> values_;
    std::map<int, std::shared_ptr<Flight>> flights_;
    LruIndex lru_;
    CacheStats stats_;
};
