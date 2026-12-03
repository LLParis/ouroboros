#include "budget.hpp"

Budget::Budget(long bytes) : capacity_(ROUND_UP(bytes, kBlock)) {}

Extent Budget::reserve(long bytes) {
    if (bytes > capacity_ - used_) return Extent{used_, 0};
    const Extent extent{used_, bytes};
    used_ += bytes;
    return extent;
}

long Budget::free_blocks() const { return (capacity_ - used_) / KIB(4); }

int Budget::percent_used() const { return PERCENT(used_, capacity_); }
