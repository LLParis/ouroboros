#pragma once
#include <algorithm>
#include <cstddef>
#include <new>
#include <stdexcept>
#include <utility>

#include "raw_buffer.hpp"

// A growable array of T on top of RawBuffer<T>.
//
// CAPACITY
// - A default-constructed array has capacity 0 and has allocated nothing.
// - When an operation needs room for n elements and n > capacity(), the new
//   capacity is the largest of: n, twice the old capacity, and 4.
//   reserve and shrink_to_fit are the exceptions (see them). No other
//   operation ever changes the capacity, and none ever lowers it except
//   shrink_to_fit, move-from and assignment.
// - Asking for more than RawBuffer<T>::max_count() elements throws
//   std::length_error and leaves the array unchanged.
//
// ELEMENT LIFETIME
// - Every element is destroyed exactly once: when it is erased, popped,
//   cleared, resized away, replaced by an assignment to the array, or when the
//   array dies. Nothing else is ever destroyed.
// - When elements have to be carried over to new storage they are moved only
//   if T's move constructor is noexcept; otherwise they are copied.
//
// ALIASING
// - Every `const T&` parameter may refer to an element of this very array, at
//   any position, whether or not the call has to grow or shift the array. The
//   call behaves as if the caller had passed a separate copy of that element
//   made before the call.
//
// EXCEPTIONS
// - "Unchanged" below means: same size, same capacity, same data() pointer and
//   equal elements, as if the call had never happened, and no element leaked.
// - push_back, reserve, shrink_to_fit, copy assignment, and insert at
//   index == size() leave the array unchanged when a constructor of T throws,
//   and pass the exception on.
// - Any other operation that lets an exception of T escape leaves the array
//   valid with no element leaked or destroyed twice.
// - Index errors throw std::out_of_range and leave the array unchanged.
template <class T>
class DynArray {
public:
    DynArray() noexcept = default;

    // A copy has capacity() == size() == o.size().
    DynArray(const DynArray& o) : buf_(o.size_) {
        try {
            for (; size_ < o.size_; ++size_) ::new (static_cast<void*>(buf_.data() + size_)) T(o.buf_.data()[size_]);
        } catch (...) {
            destroy(0, size_);
            throw;
        }
    }

    // The source is left empty with capacity 0; the new array takes over the
    // source's storage, so data() and capacity() carry over and no T is
    // constructed.
    DynArray(DynArray&& o) noexcept : buf_(std::move(o.buf_)), size_(o.size_) { o.size_ = 0; }

    // Afterwards *this equals o, with capacity() == o.size(). If a copy
    // throws, *this is unchanged. Assigning an array to itself changes
    // nothing, capacity included.
    DynArray& operator=(const DynArray& o) {
        if (this != &o) {
            DynArray tmp(o);
            swap(tmp);
        }
        return *this;
    }

    // The elements *this held are destroyed, *this takes over o's storage
    // (data() and capacity() carry over, no T is constructed) and o is left
    // empty with capacity 0. Move-assigning an array to itself changes nothing.
    DynArray& operator=(DynArray&& o) noexcept {
        if (this != &o) {
            destroy(0, size_);
            buf_ = std::move(o.buf_);
            size_ = o.size_;
            o.size_ = 0;
        }
        return *this;
    }

    ~DynArray() { destroy(0, size_); }

    void swap(DynArray& o) noexcept {
        buf_.swap(o.buf_);
        std::swap(size_, o.size_);
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return buf_.capacity(); }
    bool empty() const noexcept { return size_ == 0; }
    T* data() noexcept { return buf_.data(); }
    const T* data() const noexcept { return buf_.data(); }

    // Unchecked access.
    T& operator[](std::size_t i) noexcept { return buf_.data()[i]; }
    const T& operator[](std::size_t i) const noexcept { return buf_.data()[i]; }

    // Checked access: throws std::out_of_range when i >= size().
    T& at(std::size_t i) {
        if (i >= size_) throw std::out_of_range("DynArray::at");
        return buf_.data()[i];
    }
    const T& at(std::size_t i) const {
        if (i >= size_) throw std::out_of_range("DynArray::at");
        return buf_.data()[i];
    }

    // Appends a copy of value.
    void push_back(const T& value) {
        if (size_ == buf_.capacity()) {
            reallocate(grown(size_ + 1), &value);
            return;
        }
        ::new (static_cast<void*>(buf_.data() + size_)) T(value);
        ++size_;
    }

    // Removes the last element. Throws std::out_of_range on an empty array.
    void pop_back() {
        if (size_ == 0) throw std::out_of_range("DynArray::pop_back");
        destroy(size_ - 1, size_);
        --size_;
    }

    // Inserts a copy of value before position index (index == size() appends,
    // with exactly the behavior of push_back). The elements from index on move
    // up by one and keep their order. Throws std::out_of_range when
    // index > size().
    void insert(std::size_t index, const T& value) {
        if (index > size_) throw std::out_of_range("DynArray::insert");
        if (index == size_) {
            push_back(value);
            return;
        }
        T tmp(value);
        if (size_ == buf_.capacity()) reallocate(grown(size_ + 1), nullptr);
        T* p = buf_.data();
        ::new (static_cast<void*>(p + size_)) T(std::move(p[size_ - 1]));
        ++size_;
        for (std::size_t i = size_ - 2; i > index; --i) p[i] = std::move(p[i - 1]);
        p[index] = tmp;
    }

    // Removes the elements at positions [first, last) and returns first. The
    // elements after the range move down and keep their order. An empty range
    // is allowed and does nothing. Throws std::out_of_range when first > last
    // or last > size().
    std::size_t erase(std::size_t first, std::size_t last) {
        if (first > last || last > size_) throw std::out_of_range("DynArray::erase");
        std::size_t n = last - first;
        T* p = buf_.data();
        for (std::size_t i = last; i < size_; ++i) p[i - n] = std::move(p[i]);
        destroy(size_ - n, size_);
        size_ -= n;
        return first;
    }

    // Makes size() == n: removes elements from the end, or appends
    // value-initialized ones.
    void resize(std::size_t n) {
        if (n < size_) {
            destroy(n, size_);
            size_ = n;
            return;
        }
        if (n > buf_.capacity()) reallocate(grown(n), nullptr);
        for (; size_ < n; ++size_) ::new (static_cast<void*>(buf_.data() + size_)) T();
    }

    // Destroys every element; the capacity stays.
    void clear() noexcept {
        destroy(0, size_);
        size_ = 0;
    }

    // If n > capacity(), the capacity becomes exactly n. Otherwise nothing
    // happens.
    void reserve(std::size_t n) {
        if (n > buf_.capacity()) reallocate(n, nullptr);
    }

    // The capacity becomes exactly size(). An empty array gives its storage
    // back: capacity() == 0 and data() == nullptr.
    void shrink_to_fit() {
        if (size_ < buf_.capacity()) reallocate(size_, nullptr);
    }

private:
    std::size_t grown(std::size_t needed) const noexcept {
        return std::max({needed, buf_.capacity() * 2, std::size_t(4)});
    }

    void destroy(std::size_t first, std::size_t last) noexcept {
        for (std::size_t i = first; i < last; ++i) buf_.data()[i].~T();
    }

    // Carries the elements over to storage for new_cap elements. When extra is
    // not null, a copy of *extra becomes the new last element.
    void reallocate(std::size_t new_cap, const T* extra) {
        RawBuffer<T> fresh(new_cap);
        T* dst = fresh.data();
        std::size_t made = 0;
        bool extra_made = false;
        try {
            if (extra) {
                ::new (static_cast<void*>(dst + size_)) T(*extra);
                extra_made = true;
            }
            for (; made < size_; ++made) {
                ::new (static_cast<void*>(dst + made)) T(std::move_if_noexcept(buf_.data()[made]));
            }
        } catch (...) {
            for (std::size_t i = 0; i < made; ++i) dst[i].~T();
            if (extra_made) dst[size_].~T();
            throw;
        }
        destroy(0, size_);
        buf_ = std::move(fresh);
        if (extra) ++size_;
    }

    RawBuffer<T> buf_;
    std::size_t size_ = 0;
};

