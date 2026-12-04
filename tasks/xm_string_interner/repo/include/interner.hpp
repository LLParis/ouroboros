#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

// Gives every distinct string one small id and one stored copy.
//
// Contract.
//
//  I1 Ids. intern(s) returns the id of the stored string equal to s, storing
//     a copy of s first when there is none. Ids are dense: counting from
//     construction or the last clear(), the n-th distinct string gets id
//     n - 1. Equal strings always get the same id and different strings
//     different ids. Strings are compared byte for byte, whatever bytes they
//     hold (including '\0') and however long they are; the empty string is a
//     string like any other. find(s) gives the id of s, if stored, without
//     storing anything.
//
//  I2 Handles. view(id) is the stored copy. A view and a c_str() pointer stay
//     valid, and keep pointing at the same bytes with the same contents, for
//     the lifetime of the interner (until clear() or destruction), however
//     many strings are interned after them. The bytes at c_str(id) are the
//     string followed by a '\0'. view() and c_str() throw std::out_of_range
//     for an id that is not currently assigned.
//
//  I3 Arguments. The interner never keeps a reference to the caller's
//     argument: s may be a view of a temporary that dies right after the
//     call, and s may be a view into this interner's own stored strings.
//
//  I4 Counters. size() is the number of distinct strings stored and bytes()
//     the sum of their lengths.
//
//  I5 clear() forgets every string and releases all storage; ids start from
//     0 again.
//
//  I6 Copies and moves. A copy holds equal strings under the same ids, in
//     storage of its own: changing or destroying either one never affects the
//     other. A move hands the storage over: views and c_str() pointers taken
//     from the source stay valid and now belong to the target. A moved-from
//     interner is empty and fully usable. Assigning an interner to itself,
//     by copy or by move, changes nothing.
class Interner {
public:
    using Id = std::uint32_t;
    static constexpr std::size_t kBlockSize = 256;

    Interner() = default;
    Interner(const Interner& other);
    Interner& operator=(const Interner& other);
    Interner(Interner&& other) noexcept = default;
    Interner& operator=(Interner&& other) noexcept = default;
    ~Interner() = default;

    Id intern(std::string_view s);
    std::optional<Id> find(std::string_view s) const;
    std::string_view view(Id id) const;
    const char* c_str(Id id) const;

    std::size_t size() const { return views_.size(); }
    std::size_t bytes() const { return bytes_; }
    void clear();

private:
    char* store(std::string_view s);
    void grow(std::size_t need);

    std::unique_ptr<char[]> buf_;
    std::size_t cap_ = 0;
    char* cur_ = nullptr;
    std::size_t left_ = 0;
    std::vector<std::string_view> views_;
    std::unordered_map<std::string_view, Id> index_;
    std::size_t bytes_ = 0;
};

