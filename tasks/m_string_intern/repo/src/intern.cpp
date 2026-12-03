#include "intern.hpp"

std::string_view InternPool::intern(std::string_view text) {
    auto found = index_.find(text);
    if (found != index_.end()) return *found;
    storage_.emplace_back(text);
    std::string_view stored = storage_.back();
    index_.insert(text);
    return stored;
}

