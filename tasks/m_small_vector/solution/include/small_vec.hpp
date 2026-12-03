#pragma once
#include <cstddef>
#include <new>
#include <utility>

// A vector that keeps up to N elements (N >= 1) inside the object and moves to
// the heap beyond that. Every element is destroyed exactly once.
//
// Copies are independent. A vector that has been moved from is empty and fully
// usable: it can be pushed to without limit and assigned to. Assigning a vector
// to itself, by copy or by move, leaves its contents unchanged.
//
// value in push_back and insert may refer to an element of this same vector,
// whether or not the call has to grow the storage. The new element gets the value
// that element had before the call.
template <typename T, std::size_t N>
class SmallVec {
public:
    SmallVec() = default;
    SmallVec(const SmallVec& o) { copy_from(o); }
    SmallVec(SmallVec&& o) noexcept { take(o); }
    SmallVec& operator=(const SmallVec& o) {
        if (this != &o) {
            clear();
            copy_from(o);
        }
        return *this;
    }
    SmallVec& operator=(SmallVec&& o) noexcept {
        if (this != &o) {
            clear();
            release();
            take(o);
        }
        return *this;
    }
    ~SmallVec() {
        clear();
        release();
    }

    std::size_t size() const { return size_; }
    std::size_t capacity() const { return cap_; }
    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }
    T& operator[](std::size_t i) { return data_[i]; }
    const T& operator[](std::size_t i) const { return data_[i]; }

    void push_back(const T& value) {
        T copy(value);
        if (size_ == cap_) grow(cap_ * 2);
        new (data_ + size_) T(std::move(copy));
        ++size_;
    }

    void pop_back() { data_[--size_].~T(); }

    void clear() {
        while (size_ > 0) pop_back();
    }

    // Inserts before pos and returns a pointer to the new element.
    T* insert(const T* pos, const T& value) {
        std::size_t at = static_cast<std::size_t>(pos - data_);
        T copy(value);
        if (size_ == cap_) grow(cap_ * 2);
        if (at == size_) {
            new (data_ + size_) T(std::move(copy));
        } else {
            new (data_ + size_) T(std::move(data_[size_ - 1]));
            for (std::size_t i = size_ - 1; i > at; --i) data_[i] = std::move(data_[i - 1]);
            data_[at] = std::move(copy);
        }
        ++size_;
        return data_ + at;
    }

    // Removes the element at pos and returns a pointer to the one after it.
    T* erase(const T* pos) {
        std::size_t at = static_cast<std::size_t>(pos - data_);
        for (std::size_t i = at; i + 1 < size_; ++i) data_[i] = std::move(data_[i + 1]);
        pop_back();
        return data_ + at;
    }

private:
    T* inline_ptr() { return reinterpret_cast<T*>(inline_); }
    bool on_heap() { return data_ != inline_ptr(); }

    void grow(std::size_t cap) {
        T* fresh = static_cast<T*>(::operator new(cap * sizeof(T)));
        for (std::size_t i = 0; i < size_; ++i) {
            new (fresh + i) T(std::move(data_[i]));
            data_[i].~T();
        }
        release();
        data_ = fresh;
        cap_ = cap;
    }

    void release() {
        if (on_heap()) {
            ::operator delete(data_);
            data_ = inline_ptr();
            cap_ = N;
        }
    }

    void copy_from(const SmallVec& o) {
        if (o.size_ > cap_) grow(o.size_);
        for (std::size_t i = 0; i < o.size_; ++i) new (data_ + i) T(o.data_[i]);
        size_ = o.size_;
    }

    void take(SmallVec& o) noexcept {
        if (o.on_heap()) {
            data_ = o.data_;
            cap_ = o.cap_;
            size_ = o.size_;
            o.data_ = o.inline_ptr();
            o.cap_ = N;
            o.size_ = 0;
        } else {
            for (std::size_t i = 0; i < o.size_; ++i) {
                new (data_ + i) T(std::move(o.data_[i]));
                o.data_[i].~T();
            }
            size_ = o.size_;
            o.size_ = 0;
        }
    }

    alignas(T) unsigned char inline_[N * sizeof(T)];
    T* data_ = inline_ptr();
    std::size_t size_ = 0;
    std::size_t cap_ = N;
};

