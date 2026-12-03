#include "intern.hpp"

#include <utility>

InternPool::InternPool(const InternPool& other) : storage_(other.storage_) {
    for (const std::string& s : storage_) index_.insert(std::string_view(s));
}

InternPool& InternPool::operator=(const InternPool& other) {
    if (this != &other) {
        InternPool copy(other);
        *this = std::move(copy);
    }
    return *this;
}

std::string_view InternPool::intern(std::string_view text) {
    auto found = index_.find(text);
    if (found != index_.end()) return *found;
    storage_.emplace_back(text);
    std::string_view stored = storage_.back();
    index_.insert(stored);
    return stored;
}

