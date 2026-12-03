#pragma once
#include <cstddef>
#include <map>
#include <optional>
#include <string>

#include "rwlock.hpp"

// Named counters, safe to use from any number of threads at once. Lookups share
// the lock; changes hold it alone. No update is ever lost.
class Table {
public:
    // A copy of the current value, or std::nullopt if the key is missing.
    std::optional<long> get(const std::string& key) const;
    // Adds delta, first creating the key at 0 if it is missing.
    void add(const std::string& key, long delta);
    std::size_t size() const;
    long total() const;

private:
    mutable RwLock lock_;
    std::map<std::string, long> map_;
};
