#ifndef BUDGET_HPP
#define BUDGET_HPP

#include "bytes.hpp"

// A fixed budget of bytes, handed out front to back.
class Budget {
public:
    // The budget is made of blocks of 4 KiB.
    static constexpr long kBlock = KIB(4);

    // The capacity is `bytes` rounded up to whole blocks.
    explicit Budget(long bytes);

    long capacity() const { return capacity_; }
    long used() const { return used_; }

    // Reserves the next `bytes` bytes and returns where they are. When they do not fit,
    // nothing is reserved and the result has length 0 and offset used().
    Extent reserve(long bytes);

    // Whole blocks that no reservation has touched yet.
    long free_blocks() const;

    // used() as a percentage of capacity().
    int percent_used() const;

private:
    long capacity_;
    long used_ = 0;
};

static_assert(MIB(1) / KIB(4) == 256, "one mebibyte is 256 blocks");

#endif
