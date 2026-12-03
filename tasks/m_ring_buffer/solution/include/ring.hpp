#pragma once
#include <algorithm>
#include <cstddef>
#include <new>
#include <optional>
#include <utility>
#include <vector>

enum class FullPolicy { Reject, Overwrite };

// Fixed capacity double ended ring. Logical index 0 is the front.
// Every element is constructed once and destroyed once: when it is popped, when
// it is discarded, or when the ring dies.
//
// Capacity zero is allowed: the ring stores nothing and every push returns false.
// push_back on a full ring: Reject returns false and changes nothing. Overwrite
// discards the front element, stores the new one at the back and returns true.
// push_front on a full ring: Reject returns false and changes nothing. Overwrite
// discards the back element, stores the new one at the front and returns true.
// dropped() counts every element discarded by a push or by resize.
//
// Copies are independent. Copying or assigning carries the capacity, the policy,
// the contents and the dropped count. A moved-from ring is empty, has capacity 0
// and dropped count 0, and is still safe to use and to assign to.
template <typename T>
class Ring {
public:
    Ring(std::size_t capacity, FullPolicy policy)
        : cap_(capacity), policy_(policy),
          slots_(capacity ? static_cast<T*>(::operator new(capacity * sizeof(T))) : nullptr) {}

    Ring(const Ring& other) : Ring(other.cap_, other.policy_) {
        dropped_ = other.dropped_;
        for (std::size_t i = 0; i < other.count_; ++i) {
            new (slots_ + i) T(other[i]);
            ++count_;
        }
    }

    Ring(Ring&& other) noexcept
        : cap_(other.cap_), policy_(other.policy_), slots_(other.slots_),
          head_(other.head_), count_(other.count_), dropped_(other.dropped_) {
        other.slots_ = nullptr;
        other.cap_ = other.head_ = other.count_ = other.dropped_ = 0;
    }

    Ring& operator=(Ring other) noexcept {
        swap(other);
        return *this;
    }

    ~Ring() {
        clear();
        ::operator delete(slots_);
    }

    void swap(Ring& other) noexcept {
        std::swap(cap_, other.cap_);
        std::swap(policy_, other.policy_);
        std::swap(slots_, other.slots_);
        std::swap(head_, other.head_);
        std::swap(count_, other.count_);
        std::swap(dropped_, other.dropped_);
    }

    std::size_t size() const { return count_; }
    std::size_t capacity() const { return cap_; }
    std::size_t dropped() const { return dropped_; }
    FullPolicy policy() const { return policy_; }

    // i must be less than size().
    T& operator[](std::size_t i) { return slots_[wrap(head_ + i)]; }
    const T& operator[](std::size_t i) const { return slots_[wrap(head_ + i)]; }

    bool push_back(T value) {
        if (cap_ == 0) return false;
        if (count_ == cap_) {
            if (policy_ == FullPolicy::Reject) return false;
            pop_front();
            ++dropped_;
        }
        new (slots_ + wrap(head_ + count_)) T(std::move(value));
        ++count_;
        return true;
    }

    bool push_front(T value) {
        if (cap_ == 0) return false;
        if (count_ == cap_) {
            if (policy_ == FullPolicy::Reject) return false;
            pop_back();
            ++dropped_;
        }
        head_ = head_ == 0 ? cap_ - 1 : head_ - 1;
        new (slots_ + head_) T(std::move(value));
        ++count_;
        return true;
    }

    // Removes and returns the front element, or nothing when empty.
    std::optional<T> pop_front() {
        if (count_ == 0) return std::nullopt;
        std::optional<T> out(std::move(slots_[head_]));
        slots_[head_].~T();
        head_ = wrap(head_ + 1);
        --count_;
        return out;
    }

    // Removes and returns the back element, or nothing when empty.
    std::optional<T> pop_back() {
        if (count_ == 0) return std::nullopt;
        std::size_t last = wrap(head_ + count_ - 1);
        std::optional<T> out(std::move(slots_[last]));
        slots_[last].~T();
        --count_;
        return out;
    }

    void clear() {
        while (count_ > 0) pop_front();
    }

    // Changes the capacity. When shrinking below size(), the elements nearest the
    // back are kept in order and the rest are discarded and counted as dropped.
    void resize(std::size_t capacity) {
        Ring next(capacity, policy_);
        std::size_t keep = std::min(count_, capacity);
        for (std::size_t i = count_ - keep; i < count_; ++i) {
            next.push_back(std::move((*this)[i]));
        }
        next.dropped_ = dropped_ + (count_ - keep);
        swap(next);
    }

    // Front to back.
    std::vector<T> to_vector() const {
        std::vector<T> out;
        for (std::size_t i = 0; i < count_; ++i) out.push_back((*this)[i]);
        return out;
    }

private:
    std::size_t wrap(std::size_t i) const { return i >= cap_ ? i - cap_ : i; }

    std::size_t cap_;
    FullPolicy policy_;
    T* slots_;
    std::size_t head_ = 0;
    std::size_t count_ = 0;
    std::size_t dropped_ = 0;
};

