#pragma once
#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <unordered_set>

// Stores one copy of each distinct string.
//
// A view returned by intern stays valid and unchanged for as long as the pool
// holding the string lives, however many strings are interned later. Interning
// equal text again returns a view of the same characters. The text passed in
// need not outlive the call, and it may be a view into this pool.
//
// A copy of a pool owns its own strings: it keeps working after the original
// dies, and views it returns never point into the original. Assignment does the
// same. Moving a pool moves its strings: views already handed out stay valid
// while the destination pool lives.
class InternPool {
public:
    InternPool() = default;
    InternPool(const InternPool& other);
    InternPool(InternPool&&) = default;
    InternPool& operator=(const InternPool& other);
    InternPool& operator=(InternPool&&) = default;

    std::string_view intern(std::string_view text);
    bool contains(std::string_view text) const { return index_.count(text) != 0; }
    std::size_t size() const { return storage_.size(); }

private:
    std::deque<std::string> storage_;
    std::unordered_set<std::string_view> index_;
};

