#pragma once
#include <cstddef>
#include <list>
#include <unordered_map>
#include <utility>
#include <vector>

// Least recently used cache. get and put both count as a use.
class LruCache {
public:
    // A capacity of zero means the cache stores nothing.
    explicit LruCache(std::size_t capacity);

    // On a hit, writes value, marks the key most recently used, returns true.
    bool get(int key, int& value);

    // Inserts or overwrites, marks the key most recently used, and evicts the
    // least recently used key if the cache is over capacity.
    void put(int key, int value);

    std::size_t size() const;

    // Keys from most recently used to least recently used.
    std::vector<int> keys_by_recency() const;

private:
    std::size_t capacity_;
    std::list<std::pair<int, int>> items_;
    std::unordered_map<int, std::list<std::pair<int, int>>::iterator> index_;
};
