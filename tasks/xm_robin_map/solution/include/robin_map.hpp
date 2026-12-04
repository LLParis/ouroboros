#pragma once
#include <cstddef>
#include <functional>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "slot_table.hpp"

// A hash map with open addressing and Robin Hood probing. K and V must be
// nothrow move constructible.
//
// CAPACITY
// - capacity() is 0 (nothing allocated) or a power of two >= 8.
// - Inserting a NEW key grows the table first when (size() + 1) * 4 >
//   capacity() * 3; the new capacity is 8 if it was 0 and twice the old
//   one otherwise. Looking at, or trying to insert, a key that is already
//   present never changes anything, capacity included.
// - reserve(n) makes capacity() the smallest allowed capacity c with
//   n * 4 <= c * 3 if that is more than the current capacity; otherwise, and
//   for n == 0, it does nothing. reserve(n) with n > max_size() throws
//   std::length_error and changes nothing.
// - erase and clear never change the capacity.
// - A copy-constructed or copy-assigned map has the capacity reserve(size())
//   gives an empty map. A moved-from map has size() == 0 and capacity() == 0
//   and can be used again.
//
// LAYOUT (visible through distance_at and key_at, and part of the contract)
// - A key with hash h has the home slot h & (capacity() - 1). Its element
//   sits `distance` slots after the home slot, wrapping from the last slot
//   to slot 0. distance_at(s) is that distance, or npos for an empty slot.
// - After every operation: if slot s holds an element with distance d > 0,
//   then the slot before s (wrapping) holds an element with distance of at
//   least d - 1. So there are no gaps between an element and its home slot,
//   and no markers for erased elements: a slot is empty or holds a live
//   element.
//
// ELEMENTS
// - Every element is destroyed exactly once: when it is erased or cleared,
//   when its map is assigned over, or when the map dies.
// - Pointers returned by find and insert stay valid until the next insert
//   of a new key, erase, clear, reserve or assignment.
//
// ALIASING AND EXCEPTIONS
// - The key and the value passed to insert may refer to a key or value
//   stored in this map; the call behaves as if the caller had passed copies
//   made before the call.
// - If copying the key or the value throws inside insert, the map is exactly
//   as before the call, capacity and layout included.
// - If a copy throws inside the copy constructor nothing is leaked; copy
//   assignment then leaves *this unchanged.
// - Assigning a map to itself, by copy or by move, changes nothing.
template <class K, class V, class Hash = std::hash<K>>
class RobinMap {
    static_assert(std::is_nothrow_move_constructible_v<K> && std::is_nothrow_move_constructible_v<V>);

public:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);
    static constexpr std::size_t kMaxCapacity = std::size_t(1) << 40;

    struct Entry {
        K key;
        V value;
    };

    static constexpr std::size_t max_size() noexcept { return kMaxCapacity / 4 * 3; }

    RobinMap() noexcept = default;

    RobinMap(const RobinMap& o) {
        try {
            reserve(o.size_);
            for (std::size_t i = 0; i < o.table_.capacity(); ++i) {
                if (o.table_.mark(i)) insert(o.table_.at(i)->key, o.table_.at(i)->value);
            }
        } catch (...) {
            destroy_all();
            throw;
        }
    }

    RobinMap(RobinMap&& o) noexcept : table_(std::move(o.table_)), size_(o.size_) { o.size_ = 0; }

    RobinMap& operator=(const RobinMap& o) {
        if (this != &o) {
            RobinMap tmp(o);
            swap(tmp);
        }
        return *this;
    }

    RobinMap& operator=(RobinMap&& o) noexcept {
        if (this != &o) {
            destroy_all();
            table_ = std::move(o.table_);
            size_ = o.size_;
            o.size_ = 0;
        }
        return *this;
    }

    ~RobinMap() { destroy_all(); }

    void swap(RobinMap& o) noexcept {
        table_.swap(o.table_);
        std::swap(size_, o.size_);
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    std::size_t capacity() const noexcept { return table_.capacity(); }

    // The value stored under key, or nullptr.
    V* find(const K& key) noexcept {
        std::size_t i = find_index(key);
        return i == npos ? nullptr : &table_.at(i)->value;
    }
    const V* find(const K& key) const noexcept {
        std::size_t i = find_index(key);
        return i == npos ? nullptr : &table_.at(i)->value;
    }
    bool contains(const K& key) const noexcept { return find_index(key) != npos; }

    // Adds key -> value when key is not present and returns {its value, true}.
    // When key is present, nothing changes and the result is {the value
    // already stored, false}.
    std::pair<V*, bool> insert(const K& key, const V& value) {
        std::size_t idx = find_index(key);
        if (idx != npos) return {&table_.at(idx)->value, false};
        Entry fresh{key, value};
        if ((size_ + 1) * 4 > table_.capacity() * 3) rehash(table_.capacity() ? table_.capacity() * 2 : 8);
        idx = place(std::move(fresh));
        ++size_;
        return {&table_.at(idx)->value, true};
    }

    // Removes key. Returns false, changing nothing, when it is not present.
    bool erase(const K& key) noexcept {
        std::size_t i = find_index(key);
        if (i == npos) return false;
        std::size_t mask = table_.capacity() - 1;
        table_.at(i)->~Entry();
        table_.mark(i) = 0;
        for (;;) {
            std::size_t next = (i + 1) & mask;
            std::uint32_t m = table_.mark(next);
            if (m <= 1) break;
            ::new (static_cast<void*>(table_.at(i))) Entry(std::move(*table_.at(next)));
            table_.at(next)->~Entry();
            table_.mark(i) = m - 1;
            table_.mark(next) = 0;
            i = next;
        }
        --size_;
        return true;
    }

    // Destroys every element.
    void clear() noexcept {
        for (std::size_t i = 0; i < table_.capacity(); ++i) {
            if (table_.mark(i)) {
                table_.at(i)->~Entry();
                table_.mark(i) = 0;
            }
        }
        size_ = 0;
    }

    void reserve(std::size_t n) {
        if (n > max_size()) throw std::length_error("RobinMap::reserve");
        if (n == 0) return;
        std::size_t c = 8;
        while (n * 4 > c * 3) c *= 2;
        if (c > table_.capacity()) rehash(c);
    }

    // The distance of the element in slot s from its home slot; npos when the
    // slot is empty. s must be < capacity().
    std::size_t distance_at(std::size_t s) const noexcept {
        return table_.mark(s) ? table_.mark(s) - 1 : npos;
    }
    // The key in slot s, which must hold an element.
    const K& key_at(std::size_t s) const noexcept { return table_.at(s)->key; }

private:
    std::size_t find_index(const K& key) const noexcept {
        if (table_.capacity() == 0) return npos;
        std::size_t mask = table_.capacity() - 1;
        std::size_t i = hash_(key) & mask;
        std::uint32_t d = 0;
        for (;;) {
            std::uint32_t m = table_.mark(i);
            if (m == 0 || m - 1 < d) return npos;
            if (m - 1 == d && table_.at(i)->key == key) return i;
            i = (i + 1) & mask;
            ++d;
        }
    }

    // Puts e, whose key is not present, into the table, which has room.
    // Returns the slot where e ended up.
    std::size_t place(Entry&& e) noexcept {
        std::size_t mask = table_.capacity() - 1;
        std::size_t i = hash_(e.key) & mask;
        std::uint32_t d = 0;
        std::size_t result = npos;
        Entry cur(std::move(e));
        for (;;) {
            std::uint32_t m = table_.mark(i);
            if (m == 0) {
                ::new (static_cast<void*>(table_.at(i))) Entry(std::move(cur));
                table_.mark(i) = d + 1;
                return result == npos ? i : result;
            }
            if (m - 1 < d) {
                Entry other(std::move(*table_.at(i)));
                table_.at(i)->~Entry();
                ::new (static_cast<void*>(table_.at(i))) Entry(std::move(cur));
                cur.~Entry();
                ::new (static_cast<void*>(&cur)) Entry(std::move(other));
                table_.mark(i) = d + 1;
                d = m - 1;
                if (result == npos) result = i;
            }
            i = (i + 1) & mask;
            ++d;
        }
    }

    void rehash(std::size_t new_cap) {
        SlotTable<Entry> old(new_cap);
        old.swap(table_);
        for (std::size_t i = 0; i < old.capacity(); ++i) {
            if (!old.mark(i)) continue;
            place(std::move(*old.at(i)));
            old.at(i)->~Entry();
        }
    }

    void destroy_all() noexcept {
        for (std::size_t i = 0; i < table_.capacity(); ++i) {
            if (table_.mark(i)) table_.at(i)->~Entry();
        }
        table_ = SlotTable<Entry>();
        size_ = 0;
    }

    SlotTable<Entry> table_;
    std::size_t size_ = 0;
    Hash hash_;
};

