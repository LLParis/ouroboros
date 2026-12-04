#pragma once
#include <cstddef>

// A first-in first-out store for bytes with a fixed capacity. The bytes sit
// in one array that is used as a ring: the stored bytes may start anywhere in
// the array and may continue from its end to its beginning.
//
// Contract.
//  - size() <= capacity() always. Bytes come out in the order they went in,
//    wherever in the array they happen to lie.
//  - write() stores all n bytes or none. peek() and skip() likewise do all
//    or nothing. Each returns false, and changes nothing, when the request
//    cannot be met, and the answer is right for every size_t value of its
//    arguments: no computation on them may wrap around.
//  - A request for zero bytes that is otherwise in range succeeds and reads
//    or writes nothing, whatever the pointer is.
//  - A refused write does not read from data.
//  - No member reads or writes outside the array.
//  - A copy has the same capacity and holds the same bytes in the same
//    order; the two rings are independent afterwards.
//  - A moved-from ring has capacity 0 and size 0 and owns no memory. It is
//    still a valid ring: it refuses every write of one byte or more.
class ByteRing {
public:
    // Throws std::invalid_argument when capacity is 0.
    explicit ByteRing(std::size_t capacity);
    ByteRing(const ByteRing& other);
    ByteRing(ByteRing&& other) noexcept;
    ByteRing& operator=(ByteRing other) noexcept;
    ~ByteRing();

    std::size_t capacity() const noexcept { return cap_; }
    std::size_t size() const noexcept { return size_; }
    std::size_t free_space() const noexcept { return cap_ - size_; }

    // Appends n bytes. Refused when n > free_space().
    bool write(const void* data, std::size_t n);

    // Copies n stored bytes to out, starting offset bytes after the oldest
    // stored byte, without removing anything. Refused unless the whole range
    // offset .. offset + n lies within the stored bytes.
    bool peek(std::size_t offset, void* out, std::size_t n) const;

    // Removes the n oldest bytes. Refused when n > size().
    bool skip(std::size_t n);

    void clear() noexcept;

private:
    unsigned char* buf_;
    std::size_t cap_;
    std::size_t head_ = 0;  // array index of the oldest stored byte
    std::size_t size_ = 0;
};

