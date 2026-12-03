#include "interval_set.hpp"

#include <algorithm>

void IntervalSet::add(long long lo, long long hi) {
    if (lo >= hi) return;
    auto first = std::lower_bound(r_.begin(), r_.end(), lo,
                                  [](const Range& r, long long v) { return r.second < v; });
    auto last = first;
    while (last != r_.end() && last->first <= hi) {
        lo = std::min(lo, last->first);
        hi = std::max(hi, last->second);
        ++last;
    }
    first = r_.erase(first, last);
    r_.insert(first, Range{lo, hi});
}

void IntervalSet::remove(long long lo, long long hi) {
    if (lo >= hi) return;
    auto it = std::upper_bound(r_.begin(), r_.end(), lo,
                               [](long long v, const Range& r) { return v < r.second; });
    while (it != r_.end() && it->first < hi) {
        if (it->first < lo && it->second > hi) {
            long long end = it->second;
            it->second = lo;
            r_.insert(it + 1, Range{hi, end});
            return;
        }
        if (it->first < lo) {
            it->second = lo;
            ++it;
        } else if (it->second > hi) {
            it->first = hi;
            return;
        } else {
            it = r_.erase(it);
        }
    }
}

bool IntervalSet::contains(long long x) const {
    auto it = std::upper_bound(r_.begin(), r_.end(), x,
                               [](long long v, const Range& r) { return v < r.second; });
    return it != r_.end() && it->first <= x;
}

unsigned long long IntervalSet::count() const {
    unsigned long long n = 0;
    for (const Range& r : r_) n += static_cast<unsigned long long>(r.second) - static_cast<unsigned long long>(r.first);
    return n;
}

std::optional<long long> IntervalSet::next_at_or_after(long long x) const {
    auto it = std::upper_bound(r_.begin(), r_.end(), x,
                               [](long long v, const Range& r) { return v < r.second; });
    if (it == r_.end()) return std::nullopt;
    return std::max(x, it->first);
}

IntervalSet IntervalSet::gaps(long long lo, long long hi) const {
    IntervalSet out;
    long long cur = lo;
    for (const Range& r : r_) {
        if (r.second <= cur) continue;
        if (r.first >= hi) break;
        if (r.first > cur) out.add(cur, r.first);
        cur = r.second;
    }
    if (cur < hi) out.add(cur, hi);
    return out;
}

