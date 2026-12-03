#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

// A growable sequence of bits with rank and select queries. Positions run from
// 0 to size() - 1. The bits live in 64-bit words, lowest position in the lowest
// bit of the first word.
//
// Rules for every member:
//  - Bits at positions >= size() do not exist. They are never counted, neither
//    as ones nor as zeros. A bit that comes into existence through push_back
//    has the value the caller gave, and one that comes into existence through
//    resize is zero, whatever was stored at that position earlier.
//  - get and set need i < size(). rank1 and rank0 accept 0 <= i <= size().
//    Any other index throws std::out_of_range and changes nothing.
//  - No member reads or writes outside the words it has allocated. An empty
//    sequence is valid for every member.
class BitSeq {
public:
    BitSeq() = default;
    // n bits, all zero.
    explicit BitSeq(std::size_t n);
    ~BitSeq();
    BitSeq(const BitSeq&) = delete;
    BitSeq& operator=(const BitSeq&) = delete;

    std::size_t size() const { return nbits_; }

    void push_back(bool bit);
    // Grows with zero bits, or drops the bits at the end.
    void resize(std::size_t n);

    bool get(std::size_t i) const;
    void set(std::size_t i, bool bit);
    // Inverts every bit of the sequence.
    void flip_all();

    // Number of one bits in the sequence.
    std::size_t count() const;
    // Number of one bits (rank1) or zero bits (rank0) at positions below i.
    std::size_t rank1(std::size_t i) const;
    std::size_t rank0(std::size_t i) const;
    // Position of the one bit (select1) or zero bit (select0) that has exactly
    // k bits of its own kind before it, so select1(0) is the first one bit.
    // Empty when the sequence has k or fewer bits of that kind.
    std::optional<std::size_t> select1(std::size_t k) const;
    std::optional<std::size_t> select0(std::size_t k) const;

private:
    void reserve_words(std::size_t words);

    std::uint64_t* words_ = nullptr;
    std::size_t cap_ = 0;  // allocated words
    std::size_t nbits_ = 0;
};

