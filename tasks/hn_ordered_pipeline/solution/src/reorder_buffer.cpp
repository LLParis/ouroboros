#include "reorder_buffer.hpp"

#include <stdexcept>

ReorderBuffer::ReorderBuffer(std::size_t capacity) : slots_(capacity, 0.0), full_(capacity, 0) {
    if (capacity == 0) throw std::invalid_argument("reorder buffer needs a positive capacity");
}

bool ReorderBuffer::accepts(std::size_t seq) const { return seq >= next_ && seq - next_ < slots_.size(); }

void ReorderBuffer::put(std::size_t seq, double value) {
    if (!accepts(seq)) throw std::out_of_range("sequence number outside the window");
    const std::size_t pos = seq % slots_.size();
    if (full_[pos]) throw std::logic_error("sequence number stored twice");
    slots_[pos] = value;
    full_[pos] = 1;
}

bool ReorderBuffer::pop_ready(double& value) {
    const std::size_t pos = next_ % slots_.size();
    if (!full_[pos]) return false;
    value = slots_[pos];
    full_[pos] = 0;
    ++next_;
    return true;
}

std::size_t ReorderBuffer::stored() const {
    std::size_t count = 0;
    for (char f : full_) count += f ? 1 : 0;
    return count;
}
