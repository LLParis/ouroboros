#include "interner.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

Interner::Interner(const Interner& other) : views_(other.views_), index_(other.index_), bytes_(other.bytes_) {}

Interner& Interner::operator=(const Interner& other) {
    views_ = other.views_;
    index_ = other.index_;
    bytes_ = other.bytes_;
    return *this;
}

void Interner::grow(std::size_t need) {
    const std::size_t used = cap_ - left_;
    std::size_t cap = std::max(cap_ * 2, kBlockSize);
    while (cap < used + need) cap *= 2;
    auto bigger = std::make_unique<char[]>(cap);
    if (used) std::memcpy(bigger.get(), buf_.get(), used);
    buf_ = std::move(bigger);
    cap_ = cap;
    cur_ = buf_.get() + used;
    left_ = cap - used;
}

char* Interner::store(std::string_view s) {
    const std::size_t need = s.size() + 1;
    if (need > left_) grow(need);
    char* out = cur_;
    std::memcpy(out, s.data(), s.size());
    out[s.size()] = '\0';
    cur_ += need;
    left_ -= need;
    return out;
}

Interner::Id Interner::intern(std::string_view s) {
    bytes_ += s.size();
    auto it = index_.find(s);
    if (it != index_.end()) return it->second;
    const char* p = store(s);
    const Id id = static_cast<Id>(views_.size());
    views_.emplace_back(p, s.size());
    index_.emplace(s, id);
    return id;
}

std::optional<Interner::Id> Interner::find(std::string_view s) const {
    auto it = index_.find(s);
    if (it == index_.end()) return std::nullopt;
    return it->second;
}

std::string_view Interner::view(Id id) const { return views_[id]; }

const char* Interner::c_str(Id id) const { return views_[id].data(); }

void Interner::clear() {
    views_.clear();
    buf_.reset();
    cap_ = 0;
    cur_ = nullptr;
    left_ = 0;
    bytes_ = 0;
}

