#include "sso_text.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

SsoText::SsoText() noexcept { small_[0] = '\0'; }

SsoText::SsoText(std::string_view text) {
    if (text.size() > kMaxSize) throw std::length_error("SsoText");
    if (text.size() > kInline) {
        heap_ = new char[text.size() + 1];
        cap_ = text.size();
    }
    if (!text.empty()) std::memcpy(buf(), text.data(), text.size());
    size_ = text.size();
    buf()[size_] = '\0';
}

SsoText::SsoText(const SsoText& other) : SsoText(other.view()) {}

SsoText::SsoText(SsoText&& other) noexcept : size_(other.size_), cap_(other.cap_) {
    if (other.cap_ == kInline) std::memcpy(small_, other.small_, kInline + 1);
    else heap_ = other.heap_;
    other.cap_ = kInline;
    other.size_ = 0;
    other.small_[0] = '\0';
}

SsoText& SsoText::operator=(const SsoText& other) {
    if (this != &other) assign(other.view());
    return *this;
}

SsoText& SsoText::operator=(SsoText&& other) noexcept {
    if (this == &other) return *this;
    release();
    size_ = other.size_;
    cap_ = other.cap_;
    if (other.cap_ == kInline) std::memcpy(small_, other.small_, kInline + 1);
    else heap_ = other.heap_;
    other.cap_ = kInline;
    other.size_ = 0;
    other.small_[0] = '\0';
    return *this;
}

SsoText::~SsoText() { release(); }

void SsoText::release() noexcept {
    if (cap_ != kInline) delete[] heap_;
}

void SsoText::reallocate(std::size_t new_cap) {
    char* fresh = new char[new_cap + 1];
    std::memcpy(fresh, buf(), size_ + 1);
    release();
    heap_ = fresh;
    cap_ = new_cap;
}

void SsoText::reserve(std::size_t n) {
    if (n > kMaxSize) throw std::length_error("SsoText::reserve");
    if (n > cap_) reallocate(n);
}

void SsoText::shrink_to_fit() {
    if (cap_ == kInline) return;
    if (size_ <= kInline) {
        char* old = heap_;
        std::memcpy(small_, old, size_ + 1);
        delete[] old;
        cap_ = kInline;
    } else if (size_ < cap_) {
        reallocate(size_);
    }
}

void SsoText::clear() noexcept {
    size_ = 0;
    buf()[0] = '\0';
}

SsoText& SsoText::assign(std::string_view text) {
    if (text.size() > kMaxSize) throw std::length_error("SsoText::assign");
    if (text.size() <= cap_) {
        if (!text.empty()) std::memmove(buf(), text.data(), text.size());
    } else {
        char* fresh = new char[text.size() + 1];
        std::memcpy(fresh, text.data(), text.size());
        release();
        heap_ = fresh;
        cap_ = text.size();
    }
    size_ = text.size();
    buf()[size_] = '\0';
    return *this;
}

SsoText& SsoText::append(std::string_view text) {
    if (text.empty()) return *this;
    if (text.size() > kMaxSize - size_) throw std::length_error("SsoText::append");
    const std::size_t need = size_ + text.size();
    if (need <= cap_) {
        std::memmove(buf() + size_, text.data(), text.size());
    } else {
        const std::size_t new_cap = std::max(need, cap_ * 2);
        char* fresh = new char[new_cap + 1];
        std::memcpy(fresh, buf(), size_);
        std::memcpy(fresh + size_, text.data(), text.size());
        release();
        heap_ = fresh;
        cap_ = new_cap;
    }
    size_ = need;
    buf()[size_] = '\0';
    return *this;
}

SsoText& SsoText::insert(std::size_t pos, std::string_view text) {
    if (pos > size_) throw std::out_of_range("SsoText::insert");
    if (text.empty()) return *this;
    if (text.size() > kMaxSize - size_) throw std::length_error("SsoText::insert");
    const std::string copy(text);
    const std::size_t need = size_ + copy.size();
    if (need > cap_) reallocate(std::max(need, cap_ * 2));
    char* b = buf();
    std::memmove(b + pos + copy.size(), b + pos, size_ - pos + 1);
    std::memcpy(b + pos, copy.data(), copy.size());
    size_ = need;
    return *this;
}

SsoText& SsoText::erase(std::size_t pos, std::size_t count) {
    if (pos > size_) throw std::out_of_range("SsoText::erase");
    count = std::min(count, size_ - pos);
    char* b = buf();
    std::memmove(b + pos, b + pos + count, size_ - pos - count + 1);
    size_ -= count;
    return *this;
}

SsoText& SsoText::repeat(std::size_t count) {
    if (count == 0) {
        clear();
        return *this;
    }
    if (count == 1 || size_ == 0) return *this;
    if (count > kMaxSize / size_) throw std::length_error("SsoText::repeat");
    const std::size_t total = size_ * count;
    if (total > cap_) reallocate(std::max(total, cap_ * 2));
    char* b = buf();
    for (std::size_t k = 1; k < count; ++k) std::memcpy(b + k * size_, b, size_);
    size_ = total;
    b[size_] = '\0';
    return *this;
}

int SsoText::compare(std::string_view other) const noexcept {
    const std::size_t common = std::min(size_, other.size());
    const char* mine = data();
    for (std::size_t i = 0; i < common; ++i) {
        const unsigned char a = static_cast<unsigned char>(mine[i]);
        const unsigned char b = static_cast<unsigned char>(other[i]);
        if (a != b) return a < b ? -1 : 1;
    }
    if (size_ == other.size()) return 0;
    return size_ < other.size() ? -1 : 1;
}

