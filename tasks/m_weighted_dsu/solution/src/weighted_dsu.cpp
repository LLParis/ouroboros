#include "weighted_dsu.hpp"

#include <algorithm>
#include <map>
#include <utility>

WeightedDsu::WeightedDsu(std::size_t n) : parent_(n), rank_(n, 0), size_(n, 1), off_(n, 0), sets_(n) {
    for (std::size_t i = 0; i < n; ++i) parent_[i] = i;
}

// off_[i] is x[i] - x[parent_[i]].
std::size_t WeightedDsu::find(std::size_t a) {
    std::size_t root = a;
    long long total = 0;
    while (parent_[root] != root) {
        total += off_[root];
        root = parent_[root];
    }
    while (a != root) {
        std::size_t next = parent_[a];
        long long rest = total - off_[a];
        parent_[a] = root;
        off_[a] = total;
        total = rest;
        a = next;
    }
    return root;
}

bool WeightedDsu::relate(std::size_t a, std::size_t b, long long d) {
    std::size_t ra = find(a), rb = find(b);
    long long oa = a == ra ? 0 : off_[a];
    long long ob = b == rb ? 0 : off_[b];
    if (ra == rb) return oa - ob == d;
    long long rd = d - oa + ob;
    if (rank_[ra] < rank_[rb]) {
        std::swap(ra, rb);
        rd = -rd;
    }
    parent_[rb] = ra;
    off_[rb] = -rd;
    size_[ra] += size_[rb];
    if (rank_[ra] == rank_[rb]) ++rank_[ra];
    --sets_;
    return true;
}

std::optional<long long> WeightedDsu::diff(std::size_t a, std::size_t b) {
    std::size_t ra = find(a), rb = find(b);
    if (ra != rb) return std::nullopt;
    return (a == ra ? 0 : off_[a]) - (b == rb ? 0 : off_[b]);
}

std::size_t WeightedDsu::set_size(std::size_t a) { return size_[find(a)]; }

std::vector<std::vector<std::size_t>> WeightedDsu::groups() {
    std::map<std::size_t, std::vector<std::size_t>> by_root;
    for (std::size_t i = 0; i < parent_.size(); ++i) by_root[find(i)].push_back(i);
    std::vector<std::vector<std::size_t>> out;
    for (auto& entry : by_root) out.push_back(std::move(entry.second));
    std::sort(out.begin(), out.end());
    return out;
}

