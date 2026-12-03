#pragma once
#include <cstddef>
#include <vector>

// Compensated sum. The rounding error of every addition is captured exactly
// and the captured errors are added back at the end. The capture must work
// whichever operand of an addition is larger in magnitude, so a small term is
// not lost when a later term dwarfs the running sum: {1, 1e100, 1, -1e100}
// sums to 2. The result is as accurate as a sum carried out in twice the
// working precision and then rounded. An empty input sums to 0.
double comp_sum(const std::vector<double>& x);

// Compensated dot product with the same accuracy goal: the rounding error of
// every product and of every addition is captured exactly, whether the
// products grow or shrink along the vectors, and added back at the end.
// Throws std::invalid_argument if the lengths differ. Empty vectors give 0.
double comp_dot(const std::vector<double>& a, const std::vector<double>& b);

// Running mean and variance of a stream of samples (Welford's update). It
// never stores the samples and stays accurate when they share a large offset.
class RunningStats {
public:
    void add(double x);

    // Folds another stream in. Afterwards this object reports, up to rounding,
    // what it would report if every sample of `other` had gone through add().
    // Either side may be empty.
    void merge(const RunningStats& other);

    std::size_t count() const { return n_; }

    // 0 when no sample was added.
    double mean() const;

    // Sample variance, the sum of squared deviations from the mean divided by
    // n - 1. Defined as 0 when there are fewer than two samples.
    double variance() const;

    // The same sum divided by n. Defined as 0 when there is no sample.
    double population_variance() const;

private:
    std::size_t n_ = 0;
    double mean_ = 0.0;
    double m2_ = 0.0;  // sum of squared deviations from the current mean
};
