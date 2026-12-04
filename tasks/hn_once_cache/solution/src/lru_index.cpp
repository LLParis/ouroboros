#include "lru_index.hpp"

#include <stdexcept>

void LruIndex::touch(int key) {
    auto it = where_.find(key);
    if (it != where_.end()) order_.erase(it->second);
    order_.push_back(key);
    where_[key] = std::prev(order_.end());
}

bool LruIndex::erase(int key) {
    auto it = where_.find(key);
    if (it == where_.end()) return false;
    order_.erase(it->second);
    where_.erase(it);
    return true;
}

bool LruIndex::contains(int key) const { return where_.count(key) != 0; }

std::size_t LruIndex::size() const { return where_.size(); }

int LruIndex::oldest() const {
    if (order_.empty()) throw std::logic_error("lru index is empty");
    return order_.front();
}

std::vector<int> LruIndex::order() const { return std::vector<int>(order_.begin(), order_.end()); }
