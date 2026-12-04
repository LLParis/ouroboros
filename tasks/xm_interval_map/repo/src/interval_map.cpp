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
        }
    }
    while (it != segs_.end() && it->first < hi) {
        if (it->second.hi > hi) {
            Tail rest{it->second.hi, std::move(it->second.value)};
            segs_.erase(it);
            segs_.emplace(hi, std::move(rest));
            break;
        }
        segs_.erase(it);
        ++it;
    }
}

void IntervalMap::assign(std::int64_t lo, std::int64_t hi, const std::string& value) {
    if (lo >= hi) return;
    const std::string& v = value;
    carve(lo, hi);
    auto next = segs_.lower_bound(lo);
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
    return find(lo) != nullptr && find(hi - 1) != nullptr;
}

std::vector<IntervalMap::Segment> IntervalMap::segments() const {
    std::vector<Segment> out;
    out.reserve(segs_.size());
    for (const auto& s : segs_) out.push_back(Segment{s.first, s.second.hi, s.second.value});
    return out;
}

