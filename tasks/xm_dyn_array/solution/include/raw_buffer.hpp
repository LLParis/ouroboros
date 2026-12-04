#pragma once
#include <cstddef>
#include <new>
#include <stdexcept>

// Owns one block of uninitialized storage for `capacity()` objects of type T.
// It never constructs or destroys a T; that is the job of whoever uses it.
//
// - RawBuffer() and RawBuffer(0) own nothing: data() == nullptr, capacity() == 0,
//   and no allocation is made.
// - RawBuffer(n) owns storage for exactly n objects, aligned for T (also when T
//   is over-aligned). max_count() is the largest n whose byte size fits in
//   std::size_t; RawBuffer(n) with n > max_count() throws std::length_error
//   and allocates nothing.
// - Move-only. After a move construction or a move assignment the source owns
//   nothing (data() == nullptr, capacity() == 0) and the target owns exactly
//   what the source owned; whatever the target owned before is released
//   exactly once. Assigning a buffer to itself changes nothing.
// - Every block is released exactly once, by the buffer that owns it last.
template <class T>
class RawBuffer {
public:
    static constexpr std::size_t max_count() noexcept { return static_cast<std::size_t>(-1) / sizeof(T); }

    RawBuffer() noexcept = default;

    explicit RawBuffer(std::size_t n) {
        if (n > max_count()) throw std::length_error("RawBuffer: too many elements");
        if (n == 0) return;
        ptr_ = static_cast<T*>(::operator new(n * sizeof(T), std::align_val_t{alignof(T)}));
        cap_ = n;
    }

    ~RawBuffer() { release(); }

    RawBuffer(const RawBuffer&) = delete;
    RawBuffer& operator=(const RawBuffer&) = delete;

    RawBuffer(RawBuffer&& o) noexcept : ptr_(o.ptr_), cap_(o.cap_) {
        o.ptr_ = nullptr;
        o.cap_ = 0;
    }

    RawBuffer& operator=(RawBuffer&& o) noexcept {
        if (this != &o) {
            release();
            ptr_ = o.ptr_;
            cap_ = o.cap_;
            o.ptr_ = nullptr;
            o.cap_ = 0;
        }
        return *this;
    }

    void swap(RawBuffer& o) noexcept {
        T* p = ptr_;
        ptr_ = o.ptr_;
        o.ptr_ = p;
        std::size_t c = cap_;
        cap_ = o.cap_;
        o.cap_ = c;
    }

    T* data() const noexcept { return ptr_; }
    std::size_t capacity() const noexcept { return cap_; }

private:
    void release() noexcept {
        if (ptr_) ::operator delete(ptr_, std::align_val_t{alignof(T)});
        ptr_ = nullptr;
        cap_ = 0;
    }

    T* ptr_ = nullptr;
    std::size_t cap_ = 0;
};

