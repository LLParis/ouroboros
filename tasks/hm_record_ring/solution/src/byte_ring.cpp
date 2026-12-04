#include "byte_ring.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

ByteRing::ByteRing(std::size_t capacity) : buf_(nullptr), cap_(capacity) {
    if (capacity == 0) throw std::invalid_argument("ByteRing: capacity must not be 0");
    buf_ = new unsigned char[capacity];
}

ByteRing::ByteRing(const ByteRing& other)
    : buf_(new unsigned char[other.cap_]), cap_(other.cap_), head_(other.head_), size_(other.size_) {
    if (cap_ > 0) std::memcpy(buf_, other.buf_, cap_);
}

ByteRing::ByteRing(ByteRing&& other) noexcept
    : buf_(other.buf_), cap_(other.cap_), head_(other.head_), size_(other.size_) {
    other.buf_ = nullptr;
    other.cap_ = other.head_ = other.size_ = 0;
}

ByteRing& ByteRing::operator=(ByteRing other) noexcept {
    std::swap(buf_, other.buf_);
    std::swap(cap_, other.cap_);
    std::swap(head_, other.head_);
    std::swap(size_, other.size_);
    return *this;
}

ByteRing::~ByteRing() { delete[] buf_; }

bool ByteRing::write(const void* data, std::size_t n) {
    if (n > cap_ - size_) return false;
    if (n == 0) return true;
    const std::size_t pos = (head_ + size_) % cap_;
    const std::size_t first = std::min(n, cap_ - pos);
    std::memcpy(buf_ + pos, data, first);
    if (n > first) std::memcpy(buf_, static_cast<const unsigned char*>(data) + first, n - first);
    size_ += n;
    return true;
}

bool ByteRing::peek(std::size_t offset, void* out, std::size_t n) const {
    if (offset > size_ || n > size_ - offset) return false;
    if (n == 0) return true;
    const std::size_t pos = (head_ + offset) % cap_;
    const std::size_t first = std::min(n, cap_ - pos);
    std::memcpy(out, buf_ + pos, first);
    if (n > first) std::memcpy(static_cast<unsigned char*>(out) + first, buf_, n - first);
    return true;
}

bool ByteRing::skip(std::size_t n) {
    if (n > size_) return false;
    if (n == 0) return true;
    head_ = (head_ + n) % cap_;
    size_ -= n;
    return true;
}

void ByteRing::clear() noexcept {
    head_ = 0;
    size_ = 0;
}

