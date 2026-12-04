#pragma once
#include <cstddef>
#include <new>
#include <stdexcept>
#include <utility>

#include "chunk_map.hpp"

// A double-ended queue that keeps its elements in chunks of kChunk slots.
//
// PLACEMENT
// - Elements sit in consecutive slots: after the last slot of one chunk comes
//   the first slot of the next.
// - A chunk exists exactly while it holds at least one element.
//   chunk_count() is the number of chunks, so an empty deque has none, no
//   matter how it became empty.
// - A push_back into an empty deque puts the element in the first slot of a
//   new chunk; a push_front into an empty deque puts it in the last slot of
//   a new chunk.
// - A copy-constructed deque has its first element in the first slot of its
//   first chunk, wherever the source's first element sat.
//
// STABILITY
// - An element never moves in memory, and references and pointers to it stay
//   valid, until it is removed itself, with one exception: erase (see there).
//   Pushing and popping at either end, in any amount, moves nothing.
// - Because nothing moves, the `const T&` given to a push may refer to an
//   element of this deque.
// - A move-constructed or move-assigned deque takes over the source's chunks:
//   its elements are the very same objects, at the same addresses. The source
//   is left empty with no chunks and can be used again.
//
// EXCEPTIONS
// - If T's copy constructor throws inside push_back or push_front, the deque
//   is exactly as before the call: same elements, same chunk_count().
// - If it throws inside the copy constructor, nothing is leaked: every
//   element copied so far is destroyed and every chunk freed.
// - Copy assignment leaves *this unchanged if a copy throws. Assigning a
//   deque to itself, by copy or by move, changes nothing.
// - at, front, back, pop_front, pop_back and erase throw std::out_of_range
//   when the element does not exist, and change nothing.
// - Every element is destroyed exactly once.
template <class T>
class ChunkedDeque {
public:
    static constexpr std::size_t kChunk = 8;

    ChunkedDeque() noexcept = default;

    ChunkedDeque(const ChunkedDeque& o) {
        try {
            for (std::size_t i = 0; i < o.size_; ++i) push_back(o[i]);
        } catch (...) {
            clear();
            throw;
        }
    }

    ChunkedDeque(ChunkedDeque&& o) noexcept : map_(std::move(o.map_)), head_(o.head_), size_(o.size_) {
        o.head_ = 0;
        o.size_ = 0;
    }

    ChunkedDeque& operator=(const ChunkedDeque& o) {
        if (this != &o) {
            ChunkedDeque tmp(o);
            swap(tmp);
        }
        return *this;
    }

    ChunkedDeque& operator=(ChunkedDeque&& o) noexcept {
        if (this != &o) {
            clear();
            map_ = std::move(o.map_);
            head_ = o.head_;
            size_ = o.size_;
            o.head_ = 0;
            o.size_ = 0;
        }
        return *this;
    }

    ~ChunkedDeque() { clear(); }

    void swap(ChunkedDeque& o) noexcept {
        ChunkMap<T> m(std::move(map_));
        map_ = std::move(o.map_);
        o.map_ = std::move(m);
        std::swap(head_, o.head_);
        std::swap(size_, o.size_);
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    std::size_t chunk_count() const noexcept { return map_.size(); }

    // Unchecked access.
    T& operator[](std::size_t i) noexcept { return *slot(i); }
    const T& operator[](std::size_t i) const noexcept { return *slot(i); }

    T& at(std::size_t i) {
        if (i >= size_) throw std::out_of_range("ChunkedDeque::at");
        return *slot(i);
    }
    T& front() { return at(0); }
    T& back() {
        if (size_ == 0) throw std::out_of_range("ChunkedDeque::back");
        return *slot(size_ - 1);
    }

    void push_back(const T& value) {
        std::size_t idx = head_ + size_;
        bool added = idx == map_.size() * kChunk;
        if (added) add_chunk(false);
        try {
            ::new (static_cast<void*>(map_[idx / kChunk] + idx % kChunk)) T(value);
        } catch (...) {
            if (added) {
                free_chunk(map_[map_.size() - 1]);
                map_.pop_back();
            }
            throw;
        }
        ++size_;
    }

    void push_front(const T& value) {
        bool added = head_ == 0;
        if (added) {
            add_chunk(true);
            head_ = kChunk;
        }
        try {
            ::new (static_cast<void*>(map_[0] + head_ - 1)) T(value);
        } catch (...) {
            if (added) {
                free_chunk(map_[0]);
                map_.pop_front();
                head_ = 0;
            }
            throw;
        }
        --head_;
        ++size_;
    }

    void pop_back() {
        if (size_ == 0) throw std::out_of_range("ChunkedDeque::pop_back");
        slot(size_ - 1)->~T();
        --size_;
        if (size_ == 0) {
            free_chunk(map_[0]);
            map_.clear();
            head_ = 0;
        } else if ((head_ + size_) % kChunk == 0) {
            free_chunk(map_[map_.size() - 1]);
            map_.pop_back();
        }
    }

    void pop_front() {
        if (size_ == 0) throw std::out_of_range("ChunkedDeque::pop_front");
        slot(0)->~T();
        ++head_;
        --size_;
        if (size_ == 0) {
            free_chunk(map_[0]);
            map_.clear();
            head_ = 0;
        } else if (head_ == kChunk) {
            free_chunk(map_[0]);
            map_.pop_front();
            head_ = 0;
        }
    }

    // Removes element i; the others keep their order. The elements on the
    // longer side of i do not move: when i < size() / 2 every element after i
    // stays where it is, otherwise every element before i stays where it is.
    // Elements on the other side are move-assigned one position towards i.
    void erase(std::size_t i) {
        if (i >= size_) throw std::out_of_range("ChunkedDeque::erase");
        if (i < size_ / 2) {
            for (std::size_t k = i; k > 0; --k) *slot(k) = std::move(*slot(k - 1));
            pop_front();
            return;
        }
        for (std::size_t k = i; k + 1 < size_; ++k) *slot(k) = std::move(*slot(k + 1));
        pop_back();
    }

    void clear() noexcept {
        for (std::size_t i = 0; i < size_; ++i) slot(i)->~T();
        for (std::size_t c = 0; c < map_.size(); ++c) free_chunk(map_[c]);
        map_.clear();
        head_ = 0;
        size_ = 0;
    }

private:
    static T* new_chunk() { return static_cast<T*>(::operator new(kChunk * sizeof(T), std::align_val_t{alignof(T)})); }
    static void free_chunk(T* c) noexcept { ::operator delete(c, std::align_val_t{alignof(T)}); }

    void add_chunk(bool at_front) {
        T* c = new_chunk();
        try {
            if (at_front) map_.push_front(c); else map_.push_back(c);
        } catch (...) {
            free_chunk(c);
            throw;
        }
    }

    T* slot(std::size_t i) const noexcept {
        std::size_t idx = head_ + i;
        return map_[idx / kChunk] + idx % kChunk;
    }

    ChunkMap<T> map_;
    std::size_t head_ = 0;  // slot of the first element within the first chunk
    std::size_t size_ = 0;
};

