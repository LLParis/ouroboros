#include "table.hpp"

namespace {
struct SharedHold {
    RwLock& lock;
    explicit SharedHold(RwLock& l) : lock(l) { lock.lock_shared(); }
    ~SharedHold() { lock.unlock_shared(); }
};
struct WriteHold {
    RwLock& lock;
    explicit WriteHold(RwLock& l) : lock(l) { lock.lock(); }
    ~WriteHold() { lock.unlock(); }
};
}  // namespace

std::optional<long> Table::get(const std::string& key) const {
    std::map<std::string, long>::const_iterator it;
    {
        SharedHold hold(lock_);
        it = map_.find(key);
        if (it == map_.end()) return std::nullopt;
    }
    return it->second;
}

void Table::add(const std::string& key, long delta) {
    {
        SharedHold hold(lock_);
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second += delta;
            return;
        }
    }
    WriteHold hold(lock_);
    map_[key] += delta;
}

std::size_t Table::size() const {
    SharedHold hold(lock_);
    return map_.size();
}

long Table::total() const {
    SharedHold hold(lock_);
    long sum = 0;
    for (const auto& entry : map_) sum += entry.second;
    return sum;
}
