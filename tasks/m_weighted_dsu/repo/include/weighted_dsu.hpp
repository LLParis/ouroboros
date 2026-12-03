#pragma once
#include <cstddef>
#include <optional>
#include <vector>

// Union-find over elements 0..n-1 with path compression and union by rank.
// Each element has an unknown value x[i]; relate records facts of the form
// x[a] - x[b] = d, and diff answers what the recorded facts imply.
// All indexes must be below n.
class WeightedDsu {
public:
    explicit WeightedDsu(std::size_t n);

    // The representative of a's set.
    std::size_t find(std::size_t a);

    // Records x[a] - x[b] = d. Returns true if that is new or agrees with what is
    // already known. Returns false, and changes nothing, if a and b are already
    // in one set with a different difference.
    bool relate(std::size_t a, std::size_t b, long long d);

    // x[a] - x[b], or nothing if a and b are in different sets.
    std::optional<long long> diff(std::size_t a, std::size_t b);

    std::size_t set_size(std::size_t a);
    std::size_t sets() const { return sets_; }

    // Every set, each listed in increasing order, and the sets ordered by their
    // smallest element.
    std::vector<std::vector<std::size_t>> groups();

private:
    std::vector<std::size_t> parent_;
    std::vector<unsigned> rank_;
    std::vector<std::size_t> size_;
    std::vector<long long> off_;
    std::size_t sets_;
};

