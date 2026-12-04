#pragma once
#include <cstddef>

// A double-ended list of chunk pointers. It stores the pointers only; it
// never allocates, frees or looks into a chunk.
//
// - operator[](i) is the i-th pointer counted from the front, 0 <= i < size().
// - push_front, push_back, pop_front and pop_back change one end and leave
//   the order and the values of all other pointers as they were, however many
//   pushes and pops came before, in any mix.
// - If a push throws (out of memory), the map is unchanged.
// - clear() leaves the map empty and usable.
// - Move-only. A moved-from map is empty, owns no memory, and is usable. A
//   map that is move-assigned frees what it had. Moving onto itself changes
//   nothing.
template <class T>
class ChunkMap {
public:
    ChunkMap() noexcept = default;
    ~ChunkMap() { delete[] slots_; }
    ChunkMap(const ChunkMap&) = delete;
    ChunkMap& operator=(const ChunkMap&) = delete;

    ChunkMap(ChunkMap&& o) noexcept : slots_(o.slots_), cap_(o.cap_), first_(o.first_), count_(o.count_) {
        o.slots_ = nullptr;
        o.cap_ = o.first_ = o.count_ = 0;
    }

    ChunkMap& operator=(ChunkMap&& o) noexcept {
        if (this != &o) {
            delete[] slots_;
            slots_ = o.slots_;
            cap_ = o.cap_;
            first_ = o.first_;
            count_ = o.count_;
            o.slots_ = nullptr;
            o.cap_ = o.first_ = o.count_ = 0;
        }
        return *this;
    }

    std::size_t size() const noexcept { return count_; }
    T* operator[](std::size_t i) const noexcept { return slots_[first_ + i]; }

    void push_back(T* chunk) {
        if (first_ + count_ == cap_) regrow();
        slots_[first_ + count_] = chunk;
        ++count_;
    }

    void push_front(T* chunk) {
        if (first_ == 0) regrow();
        --first_;
        slots_[first_] = chunk;
        ++count_;
    }

    void pop_back() noexcept { --count_; }

    void pop_front() noexcept {
        ++first_;
        --count_;
    }

    void clear() noexcept {
        count_ = 0;
        first_ = cap_ / 2;
    }

private:
    void regrow() {
        std::size_t cap = cap_ ? cap_ * 2 : 4;
        T** fresh = new T*[cap];
        std::size_t first = (cap - count_) / 2;
        for (std::size_t i = 0; i < count_; ++i) fresh[first + i] = slots_[first_ + i];
        delete[] slots_;
        slots_ = fresh;
        cap_ = cap;
        first_ = first;
    }

    T** slots_ = nullptr;
    std::size_t cap_ = 0;
    std::size_t first_ = 0;
    std::size_t count_ = 0;
};

