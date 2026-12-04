#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

// ---------------------------------------------------------------------------
// The byte format
//
//   W1  varint: an unsigned number of up to 64 bits, written seven bits to a
//       byte with the least significant group first. Every byte but the last
//       has its top bit set. The writer uses as few bytes as the value
//       allows, so the largest 64-bit number takes ten. A reader accepts
//       every number the writer can produce and reports a varint that runs
//       on past ten bytes as Malformed.
//   W2  Signed numbers are written as varints after a mapping that keeps
//       small magnitudes short, for every signed type up to 64 bits:
//       0, -1, 1, -2, 2, ... are written as 0, 1, 2, 3, 4, ... and so on
//       through the whole range of the type.
//   W3  fixed32: four bytes, least significant byte first.
//   W4  A read that needs more bytes than are left throws Truncated, and a
//       read that throws leaves the reader exactly where it was: the bytes
//       that are there can still be read afterwards.
// ---------------------------------------------------------------------------

namespace pack {

using Bytes = std::vector<std::uint8_t>;

// The input ended too early.
struct Truncated : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The input is complete but breaks a rule of the format.
struct Malformed : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Writer {
public:
    void put_byte(std::uint8_t byte) { bytes_.push_back(byte); }
    void put_varint(std::uint64_t value);
    void put_fixed32(std::uint32_t value);
    void put_bytes(const std::uint8_t* data, std::size_t size);

    const Bytes& bytes() const { return bytes_; }

private:
    Bytes bytes_;
};

// Reads bytes it does not own; they must outlive the reader.
class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : data_(data), size_(size) {}
    explicit Reader(const Bytes& bytes) : data_(bytes.data()), size_(bytes.size()) {}

    std::size_t remaining() const { return size_ - pos_; }
    std::size_t position() const { return pos_; }

    std::uint8_t get_byte();
    std::uint64_t get_varint();
    std::uint32_t get_fixed32();

    // The next `size` bytes, which are consumed.
    const std::uint8_t* get_bytes(std::size_t size);

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_ = 0;
};

// A 32-bit digest of the bytes. Equal bytes give equal digests.
std::uint32_t checksum(const std::uint8_t* data, std::size_t size);

}  // namespace pack
