#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Variable length integers in the LEB128 style. An unsigned value is written
// seven bits at a time, lowest bits first. Every byte except the last has its
// high bit set. The writer always produces the shortest encoding: 0 is the
// single byte 0x00, and a 64-bit value takes at most ten bytes.
//
// A signed value is first mapped to an unsigned one with the zigzag rule
// 0, -1, 1, -2, 2, ... -> 0, 1, 2, 3, 4, ... so that small magnitudes stay
// short. Every std::int64_t value, the smallest one included, round trips.

// Number of bytes put_uvarint appends for v.
std::size_t uvarint_size(std::uint64_t v);
void put_uvarint(std::vector<std::uint8_t>& out, std::uint64_t v);
void put_svarint(std::vector<std::uint8_t>& out, std::int64_t v);

enum class VarintError { None, Truncated, Overflow, Overlong };

// Reads varints from a byte range it does not own. It never reads a byte
// outside [data, data + size), and size may be 0.
//
// A read looks at the bytes from the cursor on, at most ten of them, up to and
// including the first byte whose high bit is clear (the last byte). It fails with
//   Truncated  when the range ends before a last byte is found and fewer than
//              ten bytes were there to look at;
//   Overflow   when ten bytes in a row have the high bit set, or when the tenth
//              byte is the last byte and is greater than 0x01, because the
//              value does not fit in 64 bits;
//   Overlong   when the last byte is 0x00 and is not the only byte, because the
//              same value has a shorter encoding.
// A failed read returns nothing, records the reason in error() and leaves the
// cursor where it was, so repeating the read fails the same way. A successful
// read moves the cursor just past the last byte and sets error() to None.
class VarintReader {
public:
    VarintReader(const std::uint8_t* data, std::size_t size) : data_(data), size_(size) {}

    std::optional<std::uint64_t> read_u();
    // Reads an unsigned varint and undoes the zigzag mapping. It fails exactly
    // when read_u would.
    std::optional<std::int64_t> read_s();
    // Reads and discards count varints. Stops at the first one that fails and
    // returns false, with the cursor at the start of that varint.
    bool skip(std::size_t count);

    std::size_t offset() const { return pos_; }
    std::size_t remaining() const { return size_ - pos_; }
    VarintError error() const { return error_; }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_ = 0;
    VarintError error_ = VarintError::None;
};

