#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// A thread-safe map from 64-bit keys to 64-bit values, protected by a fixed
// number of locks ("stripes") so that operations on different keys can
// usually run in parallel. Any key value is valid, negative ones included.
//
// Thread safety, for ALL member functions: any number of threads may call
// any mix of them on the same map at the same time. There must be no data
// race (the tests run under ThreadSanitizer, which also reports lock-order
// inversions), no deadlock, and every operation must take effect atomically
// as described below. How the state is represented is private to
// src/striped_map.cpp (see Impl) and may be changed freely.
class StripedMap {
public:
    // Throws std::invalid_argument if stripes == 0.
    explicit StripedMap(std::size_t stripes);
    ~StripedMap();
    StripedMap(const StripedMap&) = delete;
    StripedMap& operator=(const StripedMap&) = delete;

    // Stores value under key. Returns true if the key was absent; if it was
    // present, the old value is replaced and false is returned.
    bool insert(std::int64_t key, std::int64_t value);

    // The value stored under key, or nothing if the key is absent.
    std::optional<std::int64_t> get(std::int64_t key) const;

    // Removes key. Returns true if the key was present, false otherwise.
    bool erase(std::int64_t key);

    // The number of keys. It may be called at any time; when no other
    // operation is in progress it is exact.
    std::size_t size() const;

    // If key is present, calls fn with a reference to its value and returns
    // true; fn may change the value. If key is absent, returns false without
    // calling fn. The whole call is atomic with respect to every other
    // operation that touches this key: two threads that each visit the same
    // key and add 1 always add 2 in total.
    using Visit = std::function<void(std::int64_t&)>;
    bool visit(std::int64_t key, const Visit& fn);

    // If both keys are present, calls fn(value of key1, value of key2) and
    // returns true; if either is absent, returns false without calling fn.
    // The call is atomic with respect to every other operation that touches
    // either key or lists the map: nobody can observe one of the two values
    // updated and the other not. Threads may pass any pairs in any order at
    // the same time, e.g. one thread (a, b) while another passes (b, a);
    // that must neither deadlock nor be reported as a lock-order inversion.
    // Throws std::invalid_argument if key1 == key2.
    using VisitPair = std::function<void(std::int64_t&, std::int64_t&)>;
    bool visit_pair(std::int64_t key1, std::int64_t key2, const VisitPair& fn);

    // All entries, sorted by key in increasing order. The result is a
    // consistent picture of the whole map at one instant: each visit_pair
    // call is either completely reflected in it or not at all.
    std::vector<std::pair<std::int64_t, std::int64_t>> snapshot() const;

    // Removes every entry, atomically with respect to all other operations.
    void clear();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

