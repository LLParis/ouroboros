#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// A Fenwick tree (binary indexed tree) over size() signed 64-bit counters.
//
// Positions are 0-based: the counters sit at positions 0 .. size() - 1. A
// range is half-open: [lo, hi) covers positions lo .. hi - 1 and is empty when
// lo == hi. Every sum is exact as long as it fits in std::int64_t.
//
// Index checks: a position must be < size(), a count must be <= size(), and a
// range needs lo <= hi <= size(). A call that breaks one of these throws
// std::out_of_range and changes nothing. A tree of size 0 is valid.
class Fenwick {
public:
    // n counters, all zero.
    explicit Fenwick(std::size_t n);
    // One counter per value, in order. Runs in O(n).
    explicit Fenwick(const std::vector<std::int64_t>& values);

    std::size_t size() const { return n_; }

    // Adds delta to the counter at pos.
    void add(std::size_t pos, std::int64_t delta);
    // Makes the counter at pos equal to value.
    void assign(std::size_t pos, std::int64_t value);
    // The counter at pos.
    std::int64_t at(std::size_t pos) const;

    // Sum of the first count counters. prefix_sum(0) is 0 and
    // prefix_sum(size()) is the total.
    std::int64_t prefix_sum(std::size_t count) const;
    // Sum of the counters in [lo, hi).
    std::int64_t range_sum(std::size_t lo, std::size_t hi) const;

    // Meaningful while no counter is negative. Returns the smallest position p
    // with prefix_sum(p + 1) >= target, that is the counter at which a running
    // total first reaches target. Returns size() when the total of all
    // counters is below target. Runs in O(log n).
    std::size_t lower_bound(std::int64_t target) const;

private:
    std::size_t n_;
    std::vector<std::int64_t> tree_;  // nodes 1 .. n_; tree_[0] is unused
};

