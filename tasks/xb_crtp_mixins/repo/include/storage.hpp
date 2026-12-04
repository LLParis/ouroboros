#pragma once
#include <cstddef>
#include <vector>

namespace dsp {

// Room for up to `capacity` items.
template <class T>
class Storage {
public:
    explicit Storage(std::size_t capacity) : capacity_(capacity) { items_.reserve(capacity); }

    std::size_t capacity() const { return capacity_; }
    std::size_t size() const { return items_.size(); }
    bool empty() const { return items_.empty(); }

protected:
    std::vector<T> items_;
    std::size_t capacity_;
};

}  // namespace dsp
