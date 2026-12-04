#pragma once
#include <cstddef>
#include <limits>

#include "compensated.hpp"

enum class Variance { Population, Sample };

// One-pass statistics of a stream of weighted samples.
//
// Weights are frequency weights: add(x, 3.0) has the same effect on every
// statistic as three calls add(x) (up to rounding), and fractional weights
// interpolate between those cases. Let W be the total weight.
//
// Accuracy: for any data, every statistic must match a careful two-pass
// computation over the same doubles to 1e-10 relative (absolute for
// skewness), regardless of how the samples were split into accumulators and
// merged. This includes data with a large common offset: when the samples
// are c + d_i with |c| up to 1e9 times the spread of the d_i, mean() must be
// accurate to 1e-6 absolute, variance() to 1e-6 relative and skewness() to
// 1e-4 absolute.
class RunningStats {
public:
    // Adds sample x with weight w (default 1). Throws std::invalid_argument,
    // leaving the accumulator unchanged, if x or w is not finite or w < 0.
    // A weight of exactly 0 is accepted and leaves the accumulator unchanged.
    void add(double x, double w = 1.0);

    // Afterwards this accumulator describes all samples of both accumulators,
    // as if they had all been added here. Either side may be empty; `other`
    // is left unchanged.
    void merge(const RunningStats& other);

    std::size_t count() const;  // number of samples added with a positive weight
    double weight() const;      // W; 0 when empty

    // The weighted sum of the samples (sum of w * x), with the accuracy of
    // CompensatedSum: adding 1, 1e100, 1, -1e100 gives exactly 2, also when
    // those samples were spread over accumulators that were then merged.
    double sum() const;

    // Weighted mean; NaN when empty.
    double mean() const;

    // Population: the weighted mean squared deviation from mean(); NaN when
    // empty; 0 for a single sample.
    // Sample: the unbiased estimate for frequency weights; NaN when W <= 1.
    double variance(Variance kind = Variance::Sample) const;

    // Population skewness (g1, no small-sample correction); NaN when empty or
    // when the population variance is 0.
    double skewness() const;

    // Smallest and largest sample with a positive weight; NaN when empty.
    double min() const;
    double max() const;

private:
    std::size_t count_ = 0;
    double weight_ = 0.0;
    double mean_ = 0.0;
    double m2_ = 0.0;
    double m3_ = 0.0;
    double min_ = std::numeric_limits<double>::infinity();
    double max_ = -std::numeric_limits<double>::infinity();
    CompensatedSum sum_;
};

