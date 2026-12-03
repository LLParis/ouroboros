#pragma once
#include <optional>
#include <utility>
#include <vector>

// A set of long long values stored as half-open ranges [lo, hi). The ranges are
// kept sorted, disjoint and never touching: adding [3, 5) to [1, 3) gives [1, 5),
// whichever is added first. Any range with lo >= hi is empty, and adding or
// removing it changes nothing. Every long long value may be used as a bound.
class IntervalSet {
public:
    using Range = std::pair<long long, long long>;

    void add(long long lo, long long hi);
    // Removes [lo, hi), splitting a range in two when needed.
    void remove(long long lo, long long hi);

    bool contains(long long x) const;
    // The exact number of values in the set.
    unsigned long long count() const;
    // The smallest value in the set that is >= x.
    std::optional<long long> next_at_or_after(long long x) const;
    // The values of [lo, hi) that are not in the set.
    IntervalSet gaps(long long lo, long long hi) const;

    const std::vector<Range>& ranges() const { return r_; }

private:
    std::vector<Range> r_;
};

