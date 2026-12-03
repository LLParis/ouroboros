#include "gap_buffer.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

GapBuffer::GapBuffer(std::size_t capacity) : buf_(new char[capacity]), cap_(capacity), gap_end_(capacity) {}

GapBuffer::~GapBuffer() { delete[] buf_; }

void GapBuffer::move_to(std::size_t pos) {
    pos = std::min(pos, size());
    if (pos < gap_start_) {
        // Carry the characters between pos and the cursor across the gap.
        std::size_t n = gap_start_ - pos;
        std::memmove(buf_ + gap_end_ - n, buf_ + pos, n);
        gap_start_ -= n;
        gap_end_ -= n;
    } else if (pos > gap_start_) {
        std::size_t n = pos - gap_start_;
        std::memmove(buf_ + gap_start_, buf_ + gap_end_, n);
        gap_start_ += n;
        gap_end_ += n;
    }
}

void GapBuffer::move_by(std::ptrdiff_t delta) {
    if (delta < 0) {
        std::size_t left = static_cast<std::size_t>(-(delta + 1)) + 1;
        move_to(left > gap_start_ ? 0 : gap_start_ - left);
    } else {
        std::size_t room = size() - gap_start_;
        move_to(gap_start_ + std::min(static_cast<std::size_t>(delta), room));
    }
}

void GapBuffer::reserve_gap(std::size_t need) {
    if (gap_end_ - gap_start_ >= need) return;
    std::size_t tail = cap_ - gap_end_;
    std::size_t new_cap = std::max(cap_ * 2, gap_start_ + need + tail);
    char* fresh = new char[new_cap];
    std::memcpy(fresh, buf_, gap_start_);
    std::memcpy(fresh + new_cap - tail, buf_ + gap_end_, tail);
    delete[] buf_;
    buf_ = fresh;
    gap_end_ = new_cap - tail;
    cap_ = new_cap;
}

void GapBuffer::insert(std::string_view text) {
    if (text.empty()) return;
    reserve_gap(text.size());
    std::memcpy(buf_ + gap_start_, text.data(), text.size());
    gap_start_ += text.size();
}

std::size_t GapBuffer::erase_before(std::size_t n) {
    if (n > gap_start_) n = gap_start_;
    gap_start_ -= n;
    return n;
}

std::size_t GapBuffer::erase_after(std::size_t n) {
    n = std::min(n, cap_ - gap_end_);
    gap_end_ += n;
    return n;
}

char GapBuffer::at(std::size_t i) const {
    if (i >= size()) throw std::out_of_range("GapBuffer::at");
    return i < gap_start_ ? buf_[i] : buf_[gap_end_ + (i - gap_start_)];
}

std::string GapBuffer::text() const {
    std::string out;
    out.reserve(size());
    out.append(buf_, gap_start_);
    out.append(buf_ + gap_end_, cap_ - gap_end_);
    return out;
}

