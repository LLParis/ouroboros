#pragma once
#include <cstddef>
#include <vector>

#include "mixins.hpp"
#include "storage.hpp"

namespace dsp {

// The newest `capacity` values that were pushed.
//
// A ring of capacity 0 is allowed: it keeps nothing, and pushing to it does nothing.
// A Ring is counted (Counted) and summarised (Stats) per element type.
template <class T>
class Ring : public Storage<T>, public Stats<Ring<T>>, public Counted<Ring<T>> {
public:
    explicit Ring(std::size_t capacity) : Storage<T>(capacity) {}

    // Adds a value. When the ring is full, the oldest value makes room for it.
    void push(const T& value) {
        if (this->capacity_ == 0) return;
        if (this->items_.size() < this->capacity_) {
            this->items_.push_back(value);
        } else {
            this->items_[head_] = value;
            head_ = (head_ + 1) % this->capacity_;
        }
    }

    // The value at position `index`, where 0 is the oldest value kept and size() - 1 the
    // newest. `index` is less than size().
    const T& at(std::size_t index) const { return this->items_[(head_ + index) % this->items_.size()]; }

    // All values kept, oldest first.
    std::vector<T> values() const {
        std::vector<T> out;
        for (std::size_t i = 0; i < this->size(); ++i) out.push_back(at(i));
        return out;
    }

    bool full() const { return this->size() == this->capacity(); }

    // Forgets every value. The capacity stays.
    void clear() {
        this->items_.clear();
        head_ = 0;
    }

private:
    std::size_t head_ = 0;
};

}  // namespace dsp
