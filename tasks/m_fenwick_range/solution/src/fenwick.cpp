#include "fenwick.hpp"

#include <bit>
#include <stdexcept>

static std::size_t low_bit(std::size_t i) { return i & (~i + 1); }

Fenwick::Fenwick(std::size_t n) : n_(n), tree_(n + 1, 0) {}

Fenwick::Fenwick(const std::vector<std::int64_t>& values) : n_(values.size()), tree_(values.size() + 1, 0) {
    for (std::size_t i = 1; i <= n_; ++i) {
        tree_[i] += values[i - 1];
        std::size_t up = i + low_bit(i);
        if (up <= n_) tree_[up] += tree_[i];
    }
}

void Fenwick::add(std::size_t pos, std::int64_t delta) {
    if (pos >= n_) throw std::out_of_range("Fenwick::add");
    for (std::size_t i = pos + 1; i <= n_; i += low_bit(i)) tree_[i] += delta;
}

void Fenwick::assign(std::size_t pos, std::int64_t value) { add(pos, value - at(pos)); }

std::int64_t Fenwick::at(std::size_t pos) const {
    if (pos >= n_) throw std::out_of_range("Fenwick::at");
    return range_sum(pos, pos + 1);
}

std::int64_t Fenwick::prefix_sum(std::size_t count) const {
    if (count > n_) throw std::out_of_range("Fenwick::prefix_sum");
    std::int64_t total = 0;
    for (std::size_t i = count; i > 0; i -= low_bit(i)) total += tree_[i];
    return total;
}

std::int64_t Fenwick::range_sum(std::size_t lo, std::size_t hi) const {
    if (lo > hi || hi > n_) throw std::out_of_range("Fenwick::range_sum");
    return prefix_sum(hi) - prefix_sum(lo);
}

std::size_t Fenwick::lower_bound(std::int64_t target) const {
    std::size_t pos = 0;
    for (std::size_t step = std::bit_floor(n_); step > 0; step /= 2) {
        if (pos + step <= n_ && tree_[pos + step] < target) {
            pos += step;
            target -= tree_[pos];
        }
    }
    return pos;
}

