#include "bit_seq.hpp"

#include <bit>
#include <cstring>
#include <stdexcept>

// Kept true by every member: all allocated bits at positions >= nbits_ are zero.

static std::size_t words_for(std::size_t bits) { return (bits + 63) / 64; }

static std::uint64_t low_mask(std::size_t bits) { return (std::uint64_t(1) << bits) - 1; }

// Position inside w of its set bit number k, counting from 0.
static std::size_t nth_set(std::uint64_t w, std::size_t k) {
    while (k-- > 0) w &= w - 1;
    return static_cast<std::size_t>(std::countr_zero(w));
}

BitSeq::BitSeq(std::size_t n)
    : words_(n ? new std::uint64_t[words_for(n)]() : nullptr), cap_(words_for(n)), nbits_(n) {}

BitSeq::~BitSeq() { delete[] words_; }

void BitSeq::reserve_words(std::size_t words) {
    if (words <= cap_) return;
    std::uint64_t* fresh = new std::uint64_t[words]();
    if (cap_ > 0) std::memcpy(fresh, words_, cap_ * sizeof(std::uint64_t));
    delete[] words_;
    words_ = fresh;
    cap_ = words;
}

void BitSeq::push_back(bool bit) {
    if (nbits_ == cap_ * 64) reserve_words(cap_ ? cap_ * 2 : 1);
    if (bit) words_[nbits_ / 64] |= std::uint64_t(1) << (nbits_ % 64);
    ++nbits_;
}

void BitSeq::resize(std::size_t n) {
    if (n > nbits_) {
        reserve_words(words_for(n));
    } else {
        std::size_t w = n / 64;
        if (n % 64 != 0) words_[w++] &= low_mask(n % 64);
        for (; w < words_for(nbits_); ++w) words_[w] = 0;
    }
    nbits_ = n;
}

bool BitSeq::get(std::size_t i) const {
    if (i >= nbits_) throw std::out_of_range("BitSeq::get");
    return (words_[i / 64] >> (i % 64)) & 1;
}

void BitSeq::set(std::size_t i, bool bit) {
    if (i >= nbits_) throw std::out_of_range("BitSeq::set");
    std::uint64_t mask = std::uint64_t(1) << (i % 64);
    if (bit) words_[i / 64] |= mask;
    else words_[i / 64] &= ~mask;
}

void BitSeq::flip_all() {
    std::size_t full = nbits_ / 64;
    for (std::size_t w = 0; w < full; ++w) words_[w] = ~words_[w];
    if (nbits_ % 64 != 0) words_[full] ^= low_mask(nbits_ % 64);
}

std::size_t BitSeq::count() const {
    std::size_t ones = 0;
    for (std::size_t w = 0; w < words_for(nbits_); ++w) ones += std::popcount(words_[w]);
    return ones;
}

std::size_t BitSeq::rank1(std::size_t i) const {
    if (i > nbits_) throw std::out_of_range("BitSeq::rank1");
    std::size_t ones = 0;
    for (std::size_t w = 0; w < i / 64; ++w) ones += std::popcount(words_[w]);
    if (i % 64 != 0) ones += std::popcount(words_[i / 64] & low_mask(i % 64));
    return ones;
}

std::size_t BitSeq::rank0(std::size_t i) const { return i - rank1(i); }

std::optional<std::size_t> BitSeq::select1(std::size_t k) const {
    for (std::size_t w = 0; w < words_for(nbits_); ++w) {
        std::size_t ones = std::popcount(words_[w]);
        if (k < ones) return w * 64 + nth_set(words_[w], k);
        k -= ones;
    }
    return std::nullopt;
}

std::optional<std::size_t> BitSeq::select0(std::size_t k) const {
    for (std::size_t w = 0; w < words_for(nbits_); ++w) {
        std::uint64_t inverted = ~words_[w];
        std::size_t zeros = std::popcount(inverted);
        if (k < zeros) {
            std::size_t pos = w * 64 + nth_set(inverted, k);
            if (pos >= nbits_) return std::nullopt;
            return pos;
        }
        k -= zeros;
    }
    return std::nullopt;
}

