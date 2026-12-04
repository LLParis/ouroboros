#include "interner.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

Interner::Interner(const Interner& other) {
    for (std::string_view s : other.views_) intern(s);
}

Interner& Interner::operator=(const Interner& other) {
    if (this != &other) {
        Interner tmp(other);
        swap(tmp);
    }
    return *this;
}

Interner::Interner(Interner&& other) noexcept
    : blocks_(std::move(other.blocks_)),
      cur_(other.cur_),
      left_(other.left_),
      views_(std::move(other.views_)),
      index_(std::move(other.index_)),
      bytes_(other.bytes_) {
    other.clear();
}

Interner& Interner::operator=(Interner&& other) noexcept {
    if (this != &other) {
        Interner tmp(std::move(other));
        swap(tmp);
    }
    return *this;
}

void Interner::swap(Interner& other) noexcept {
    blocks_.swap(other.blocks_);
    std::swap(cur_, other.cur_);
    std::swap(left_, other.left_);
    views_.swap(other.views_);
    index_.swap(other.index_);
    std::swap(bytes_, other.bytes_);
}

// Copies s, plus a terminator, into storage that never moves.
char* Interner::store(std::string_view s) {
    const std::size_t need = s.size() + 1;
    if (need > left_) {
        const std::size_t size = std::max(need, kBlockSize);
        blocks_.push_back(std::make_unique<char[]>(size));
        cur_ = blocks_.back().get();
        left_ = size;
    }
    char* out = cur_;
    if (!s.empty()) std::memcpy(out, s.data(), s.size());
    out[s.size()] = '\0';
    cur_ += need;
    left_ -= need;
    return out;
}

Interner::Id Interner::intern(std::string_view s) {
    auto it = index_.find(s);
    if (it != index_.end()) return it->second;
    if (views_.size() >= std::numeric_limits<Id>::max()) throw std::length_error("Interner: out of ids");
    const char* p = store(s);
    const std::string_view stored(p, s.size());
    const Id id = static_cast<Id>(views_.size());
    views_.push_back(stored);
    try {
        index_.emplace(stored, id);
    } catch (...) {
        views_.pop_back();
        throw;
    }
    bytes_ += stored.size();
    return id;
}

std::optional<Interner::Id> Interner::find(std::string_view s) const {
    auto it = index_.find(s);
    if (it == index_.end()) return std::nullopt;
    return it->second;
}

std::string_view Interner::view(Id id) const {
    if (id >= views_.size()) throw std::out_of_range("Interner: unknown id");
    return views_[id];
}

const char* Interner::c_str(Id id) const { return view(id).data(); }

void Interner::clear() {
    index_.clear();
    views_.clear();
    blocks_.clear();
    cur_ = nullptr;
    left_ = 0;
    bytes_ = 0;
}

