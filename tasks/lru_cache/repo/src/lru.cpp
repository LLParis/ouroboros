#include "lru.hpp"

LruCache::LruCache(std::size_t capacity) : capacity_(capacity) {}

bool LruCache::get(int key, int& value) {
    auto found = index_.find(key);
    if (found == index_.end()) {
        return false;
    }
    value = found->second->second;
    return true;
}

void LruCache::put(int key, int value) {
    auto found = index_.find(key);
    if (found != index_.end()) {
        items_.erase(found->second);
        items_.emplace_front(key, value);
        return;
    }
    items_.emplace_front(key, value);
    index_[key] = items_.begin();
    if (items_.size() > capacity_) {
        auto last = std::prev(items_.end());
        items_.erase(last);
        index_.erase(last->first);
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
