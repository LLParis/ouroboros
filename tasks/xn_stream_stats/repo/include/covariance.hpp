#pragma once
#include <cstddef>

#include "running_stats.hpp"

// One-pass statistics of a stream of weighted pairs (x, y), with the same
// weight semantics, merge semantics and argument checks as RunningStats
// (an exception is thrown if x, y or w is not finite or w < 0).
//
// Accuracy: as for RunningStats, every result must match a careful two-pass
// computation over the same doubles to 1e-10 relative, however the pairs
// were split and merged. In particular results must not suffer from a large
// common offset: for x = c + d_i and y = c' + e_i with |c|, |c'| up to 1e9
// times the spread of the data, covariance() must be accurate to 1e-6
// relative and correlation() to 1e-6 absolute.
class CovarianceStats {
public:
    void add(double x, double y, double w = 1.0);
    void merge(const CovarianceStats& other);

    std::size_t count() const;  // pairs added with a positive weight
    double weight() const;      // total weight W

    double mean_x() const;  // NaN when empty
    double mean_y() const;  // NaN when empty

    // Population: weighted mean of (x - mean_x) * (y - mean_y); NaN when
    // empty. Sample: the unbiased estimate for frequency weights; NaN when
    // W <= 1.
    double covariance(Variance kind = Variance::Sample) const;

    // Pearson correlation coefficient. NaN when empty or when all x or all y
    // are equal. Always within [-1, 1], and within 1e-12 of +1 or -1 when the
    // pairs lie exactly on a line.
    double correlation() const;

private:
    std::size_t count_ = 0;
    double weight_ = 0.0;
    double s_[5] = {0.0, 0.0, 0.0, 0.0, 0.0};  // meaning private to src/covariance.cpp
};

