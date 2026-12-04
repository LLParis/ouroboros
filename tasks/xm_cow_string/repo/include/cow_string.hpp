#pragma once
#include <cstddef>
#include <string_view>

#include "shared_buf.hpp"

// A copy-on-write byte string. Several CowStrings may share one SharedBuf;
// each sees its own range of it.
//
// SHARING
// - Copying a CowString and taking a substring never allocate: the result
//   shares the source's buffer.
// - A string is the "sole owner" when it holds a buffer and use_count() == 1.
// - No operation on one CowString ever changes the bytes, the size or the
//   view() of any other CowString, no matter how the two came to share a
//   buffer and no matter what was done to either since.
//
// HOLDING NO BUFFER
// - These hold no buffer (use_count() == 0, capacity() == 0): a
//   default-constructed string, a string built from empty text, a moved-from
//   string, an empty substring, and a string after clear() or truncate(0).
// - A buffer is freed as soon as no string holds it.
//
// ALLOCATION (sb_allocations() is part of the contract)
// - CowString(text) with non-empty text allocates one buffer of capacity
//   exactly text.size().
// - A writing operation (append, set_char, reserve) allocates only when the
//   string is not the sole owner or its capacity() is too small. After any
//   writing operation that changed or had to allocate, the string is the sole
//   owner of its buffer.
// - When append has to allocate, the new capacity is the larger of the new
//   size and twice the old size. When set_char has to allocate, it is exactly
//   size(). reserve states its own.
//
// ALIASING
// - The text passed to append may be a view of this string's own bytes or of
//   any string sharing its buffer; the bytes appended are the ones the view
//   showed before the call.
// - Assigning a string to itself, by copy or by move, changes nothing.
//
// If an operation throws, the string is unchanged.
class CowString {
public:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    CowString() noexcept = default;
    CowString(std::string_view text);
    CowString(const CowString& o) noexcept;
    // o is left holding no buffer, with size 0.
    CowString(CowString&& o) noexcept;
    CowString& operator=(const CowString& o) noexcept;
    // *this gives up what it held and takes what o held; o is left holding no
    // buffer, with size 0.
    CowString& operator=(CowString&& o) noexcept;
    ~CowString();

    std::size_t size() const noexcept { return len_; }
    bool empty() const noexcept { return len_ == 0; }
    // The bytes of this string. Valid until this string is next written to,
    // assigned or destroyed.
    std::string_view view() const noexcept;
    // Number of CowStrings holding this string's buffer; 0 without a buffer.
    std::size_t use_count() const noexcept;
    // Bytes from this string's first byte to the end of its buffer; 0 without
    // a buffer.
    std::size_t capacity() const noexcept;

    // The bytes [pos, pos + len), len cut off at the end. Throws
    // std::out_of_range when pos > size().
    CowString substr(std::size_t pos, std::size_t len = npos) const;

    // Appends text. Empty text does nothing at all.
    void append(std::string_view text);
    // Replaces byte i. Throws std::out_of_range when i >= size().
    void set_char(std::size_t i, char c);
    // Keeps the first n bytes; n >= size() does nothing. Never allocates.
    void truncate(std::size_t n);
    void clear() noexcept;
    // Let need = max(n, size()). need == 0 does nothing. Otherwise the string
    // ends up the sole owner of a buffer with capacity() >= need: nothing
    // happens if it already is, else it gets a new buffer of capacity exactly
    // need. Throws std::length_error when n > sb_max_capacity().
    void reserve(std::size_t n);

private:
    // Moves this string into a new buffer of capacity cap with extra appended.
    void rehome(std::size_t cap, std::string_view extra);

    SharedBuf* buf_ = nullptr;
    std::size_t off_ = 0;
    std::size_t len_ = 0;
};

