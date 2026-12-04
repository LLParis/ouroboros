#include "cow_string.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

CowString::CowString(std::string_view text) {
    if (text.empty()) return;
    buf_ = sb_alloc(text.size());
    std::memcpy(sb_bytes(buf_), text.data(), text.size());
    len_ = text.size();
}

CowString::CowString(const CowString& o) noexcept : buf_(o.buf_), off_(o.off_), len_(o.len_) { sb_retain(buf_); }

CowString::CowString(CowString&& o) noexcept : buf_(o.buf_), off_(o.off_), len_(o.len_) {
    o.buf_ = nullptr;
    o.off_ = o.len_ = 0;
}

CowString& CowString::operator=(const CowString& o) noexcept {
    sb_retain(o.buf_);
    sb_release(buf_);
    buf_ = o.buf_;
    off_ = o.off_;
    len_ = o.len_;
    return *this;
}

CowString& CowString::operator=(CowString&& o) noexcept {
    if (this != &o) {
        sb_release(buf_);
        buf_ = o.buf_;
        off_ = o.off_;
        len_ = o.len_;
        o.buf_ = nullptr;
        o.off_ = o.len_ = 0;
    }
    return *this;
}

CowString::~CowString() { sb_release(buf_); }

std::string_view CowString::view() const noexcept {
    return buf_ ? std::string_view(sb_bytes(buf_) + off_, len_) : std::string_view();
}

std::size_t CowString::use_count() const noexcept { return buf_ ? sb_refs(buf_) : 0; }

std::size_t CowString::capacity() const noexcept { return buf_ ? sb_capacity(buf_) - off_ : 0; }

CowString CowString::substr(std::size_t pos, std::size_t len) const {
    if (pos > len_) throw std::out_of_range("CowString::substr");
    len = std::min(len, len_ - pos);
    CowString out;
    if (len == 0) return out;
    out.buf_ = buf_;
    sb_retain(buf_);
    out.off_ = off_ + pos;
    out.len_ = len;
    return out;
}

void CowString::rehome(std::size_t cap, std::string_view extra) {
    SharedBuf* fresh = sb_alloc(cap);
    char* dst = sb_bytes(fresh);
    if (len_) std::memcpy(dst, sb_bytes(buf_) + off_, len_);
    if (!extra.empty()) std::memcpy(dst + len_, extra.data(), extra.size());
    sb_release(buf_);
    buf_ = fresh;
    off_ = 0;
    len_ += extra.size();
}

void CowString::append(std::string_view text) {
    if (text.empty()) return;
    bool sole = buf_ && sb_refs(buf_) == 1;
    if (sole && text.size() <= capacity() - len_) {
        std::memcpy(sb_bytes(buf_) + off_ + len_, text.data(), text.size());
        len_ += text.size();
        return;
    }
    rehome(std::max(len_ + text.size(), 2 * len_), text);
}

void CowString::set_char(std::size_t i, char c) {
    if (i >= len_) throw std::out_of_range("CowString::set_char");
    if (sb_refs(buf_) != 1) rehome(len_, {});
    sb_bytes(buf_)[off_ + i] = c;
}

void CowString::truncate(std::size_t n) {
    if (n >= len_) return;
    if (n == 0) {
        clear();
        return;
    }
    len_ = n;
}

void CowString::clear() noexcept {
    sb_release(buf_);
    buf_ = nullptr;
    off_ = len_ = 0;
}

void CowString::reserve(std::size_t n) {
    std::size_t need = std::max(n, len_);
    if (need == 0) return;
    if (buf_ && sb_refs(buf_) == 1 && capacity() >= need) return;
    rehome(need, {});
}

