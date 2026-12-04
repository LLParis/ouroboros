#include "interval_map.hpp"

#include <iterator>
#include <utility>

void IntervalMap::carve(std::int64_t lo, std::int64_t hi) {
    auto it = segs_.lower_bound(lo);
    if (it != segs_.begin()) {
        auto left = std::prev(it);
        if (left->second.hi > lo) {
            std::int64_t old_hi = left->second.hi;
            left->second.hi = lo;
            if (old_hi > hi) segs_.emplace(hi, Tail{old_hi, left->second.value});
        }
    }
    while (it != segs_.end() && it->first < hi) {
        if (it->second.hi > hi) {
            Tail rest{it->second.hi, std::move(it->second.value)};
            segs_.erase(it);
            segs_.emplace(hi, std::move(rest));
            break;
        }
        it = segs_.erase(it);
    }
}

void IntervalMap::assign(std::int64_t lo, std::int64_t hi, const std::string& value) {
    if (lo >= hi) return;
    std::string v(value);
    carve(lo, hi);
    auto next = segs_.lower_bound(lo);
    if (next != segs_.end() && next->first == hi && next->second.value == v) {
        hi = next->second.hi;
        next = segs_.erase(next);
    }
    if (next != segs_.begin()) {
        auto left = std::prev(next);
        if (left->second.hi == lo && left->second.value == v) {
            left->second.hi = hi;
            return;
        }
    }
    segs_.emplace(lo, Tail{hi, v});
}

void IntervalMap::erase(std::int64_t lo, std::int64_t hi) {
    if (lo >= hi) return;
    carve(lo, hi);
}

const std::string* IntervalMap::find(std::int64_t x) const {
    auto it = segs_.upper_bound(x);
    if (it == segs_.begin()) return nullptr;
    --it;
    return x < it->second.hi ? &it->second.value : nullptr;
}

bool IntervalMap::bounds_at(std::int64_t x, std::int64_t& lo, std::int64_t& hi) const {
    auto it = segs_.upper_bound(x);
    if (it == segs_.begin()) return false;
    --it;
    if (x >= it->second.hi) return false;
    lo = it->first;
    hi = it->second.hi;
    return true;
}

bool IntervalMap::covered(std::int64_t lo, std::int64_t hi) const {
    if (lo >= hi) return true;
    auto it = segs_.upper_bound(lo);
    if (it == segs_.begin()) return false;
    --it;
    std::int64_t pos = lo;
    for (;;) {
        if (it->first > pos || it->second.hi <= pos) return false;
        pos = it->second.hi;
        if (pos >= hi) return true;
        ++it;
        if (it == segs_.end()) return false;
    }
}

std::vector<IntervalMap::Segment> IntervalMap::segments() const {
    std::vector<Segment> out;
    out.reserve(segs_.size());
    for (const auto& s : segs_) out.push_back(Segment{s.first, s.second.hi, s.second.value});
    return out;
}

