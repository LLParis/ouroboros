#include "lru.hpp"

LruCache::LruCache(std::size_t capacity) : capacity_(capacity) {}

bool LruCache::get(int key, int& value) {
    auto found = index_.find(key);
    if (found == index_.end()) {
        return false;
    }
    items_.splice(items_.begin(), items_, found->second);
    value = found->second->second;
    return true;
}

void LruCache::put(int key, int value) {
    if (capacity_ == 0) {
        return;
    }
    auto found = index_.find(key);
    if (found != index_.end()) {
        found->second->second = value;
        items_.splice(items_.begin(), items_, found->second);
        return;
    }
    items_.emplace_front(key, value);
    index_[key] = items_.begin();
    if (items_.size() > capacity_) {
        index_.erase(items_.back().first);
        items_.pop_back();
    }
}

std::size_t LruCache::size() const { return items_.size(); }

std::vector<int> LruCache::keys_by_recency() const {
    std::vector<int> keys;
    for (const auto& item : items_) {
        keys.push_back(item.first);
    }
    return keys;
}
