#pragma once
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <new>
#include <utility>
#include <vector>

#include "handle.hpp"

// The rules are in include/handle.hpp.
template <typename T>
class Pool {
public:
    Pool() = default;
    ~Pool();
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;

    // Constructs a T from the arguments and returns its handle.
    template <typename... Args>
    Handle emplace(Args&&... args) {
        const std::uint32_t index = take_slot();
        Slot& slot = slots_[index];
        new (slot.bytes) T(std::forward<Args>(args)...);
        slot.live = true;
        ++size_;
        return Handle{index, slot.generation};
    }

    // Stores a copy of `value`. Offered for types that can be copied.
    Handle insert(const T& value)
        requires std::copy_constructible<T>;

    bool alive(Handle handle) const;

    // Throw StaleHandle unless the handle is alive.
    T& get(Handle handle);
    const T& get(Handle handle) const;

    // False, and nothing happens, when the handle is not alive.
    bool remove(Handle handle);

    void clear();

    std::size_t size() const;

    // The number of slots the pool has made so far.
    std::size_t capacity() const;

    // Calls fn(handle, object) for the live objects.
    template <typename Fn>
    void for_each(Fn fn) {
        for (std::uint32_t i = 0; i < slots_.size(); ++i) {
            Slot& slot = slots_[i];
            if (slot.live) fn(Handle{i, slot.generation}, *slot.object());
        }
    }

    template <typename Fn>
    void for_each(Fn fn) const {
        for (std::uint32_t i = 0; i < slots_.size(); ++i) {
            const Slot& slot = slots_[i];
            if (slot.live) fn(Handle{i, slot.generation}, *slot.object());
        }
    }

private:
    struct Slot {
        alignas(T) unsigned char bytes[sizeof(T)];
        std::uint32_t generation = 1;
        bool live = false;

        T* object() { return std::launder(reinterpret_cast<T*>(bytes)); }
        const T* object() const { return std::launder(reinterpret_cast<const T*>(bytes)); }
    };

    std::uint32_t take_slot();
    void destroy(Slot& slot);

    std::deque<Slot> slots_;
    std::vector<std::uint32_t> free_;
    std::size_t size_ = 0;
};

template <typename T>
Pool<T>::~Pool() {
    for (Slot& slot : slots_) {
        if (slot.live) destroy(slot);
    }
}

template <typename T>
Handle Pool<T>::insert(const T& value)
    requires std::copy_constructible<T>
{
    return emplace(value);
}

template <typename T>
std::uint32_t Pool<T>::take_slot() {
    if (free_.empty()) {
        slots_.emplace_back();
        return static_cast<std::uint32_t>(slots_.size() - 1);
    }
    const std::uint32_t index = free_.back();
    free_.pop_back();
    return index;
}

template <typename T>
void Pool<T>::destroy(Slot& slot) {
    slot.object()->~T();
    slot.live = false;
    ++slot.generation;
}

template <typename T>
bool Pool<T>::alive(Handle handle) const {
    if (handle.slot >= slots_.size()) return false;
    const Slot& slot = slots_[handle.slot];
    return slot.live && slot.generation == handle.generation;
}

template <typename T>
T& Pool<T>::get(Handle handle) {
    if (!alive(handle)) throw StaleHandle();
    return *slots_[handle.slot].object();
}

template <typename T>
const T& Pool<T>::get(Handle handle) const {
    if (!alive(handle)) throw StaleHandle();
    return *slots_[handle.slot].object();
}

template <typename T>
bool Pool<T>::remove(Handle handle) {
    if (!alive(handle)) return false;
    destroy(slots_[handle.slot]);
    free_.push_back(handle.slot);
    --size_;
    return true;
}

template <typename T>
void Pool<T>::clear() {
    for (Slot& slot : slots_) {
        if (slot.live) destroy(slot);
    }
    free_.clear();
    for (std::size_t i = slots_.size(); i-- > 0;) free_.push_back(static_cast<std::uint32_t>(i));
    size_ = 0;
}

template <typename T>
std::size_t Pool<T>::size() const {
    return size_;
}

template <typename T>
std::size_t Pool<T>::capacity() const {
    return slots_.size();
}
