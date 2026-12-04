#include <cmath>
#include <stdexcept>
#include <vector>

#include "compensated.hpp"
#include "covariance.hpp"
#include "mini_test.hpp"
#include "running_stats.hpp"

TEST(compensated_sum_keeps_small_terms) {
    CompensatedSum s;
    for (double x : {1.0, 1e100, 1.0, -1e100}) s.add(x);
    CHECK_EQ(s.value(), 2.0);
    CompensatedSum empty;
    CHECK_EQ(empty.value(), 0.0);
}

TEST(mean_and_variance_of_a_small_sample) {
    RunningStats s;
    for (double x : {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}) s.add(x);
    CHECK_EQ(s.count(), std::size_t(8));
    CHECK_NEAR(s.mean(), 5.0, 1e-14);
    CHECK_NEAR(s.variance(Variance::Population), 4.0, 1e-14);
    CHECK_NEAR(s.variance(Variance::Sample), 32.0 / 7.0, 1e-14);
    CHECK_NEAR(s.sum(), 40.0, 0.0);
}

TEST(skewness_of_a_small_sample) {
    RunningStats s;
    for (double x : {1.0, 2.0, 3.0, 10.0}) s.add(x);
    // m2 = 12.5, m3 = 45.
    CHECK_NEAR(s.skewness(), 45.0 / std::pow(12.5, 1.5), 1e-13);
    RunningStats sym;
    for (double x : {-2.0, -1.0, 0.0, 1.0, 2.0}) sym.add(x);
    CHECK_NEAR(sym.skewness(), 0.0, 1e-15);
}

TEST(min_and_max_survive_a_merge) {
    RunningStats a, b;
    for (double x : {3.0, -1.0, 4.0}) a.add(x);
    for (double x : {10.0, 2.0}) b.add(x);
    a.merge(b);
    CHECK_EQ(a.count(), std::size_t(5));
    CHECK_EQ(a.min(), -1.0);
    CHECK_EQ(a.max(), 10.0);
}

TEST(merge_matches_a_single_stream) {
    const std::vector<double> data{1.5, -2.0, 3.25, 8.0, 0.5, 0.0, -4.0, 2.0, 6.5};
    RunningStats all, left, right;
    for (std::size_t i = 0; i < data.size(); ++i) {
        all.add(data[i]);
        (i < 4 ? left : right).add(data[i]);
    }
    left.merge(right);
    CHECK_NEAR(left.mean(), all.mean(), 1e-14);
    CHECK_NEAR(left.variance(), all.variance(), 1e-13);
    CHECK_NEAR(left.variance(Variance::Population), all.variance(Variance::Population), 1e-13);
}

TEST(covariance_with_a_large_offset) {
    CovarianceStats c;
    const double xs[] = {1.0, 2.0, 3.0, 4.0};
    const double ys[] = {2.0, 4.0, 6.0, 9.0};
    for (int i = 0; i < 4; ++i) c.add(1e9 + xs[i], 1e9 + ys[i]);
    CHECK_NEAR(c.mean_x() - 1e9, 2.5, 1e-6);
    CHECK_NEAR(c.covariance(Variance::Sample), 11.5 / 3.0, 1e-6);
    CHECK_NEAR(c.covariance(Variance::Population), 11.5 / 4.0, 1e-6);
}

TEST(covariance_of_small_numbers) {
    CovarianceStats c;
    c.add(1.0, 2.0);
    c.add(2.0, 1.0);
    c.add(3.0, 0.0);
    CHECK_NEAR(c.mean_x(), 2.0, 1e-15);
    CHECK_NEAR(c.mean_y(), 1.0, 1e-15);
    CHECK_NEAR(c.covariance(), -1.0, 1e-15);
    CHECK_NEAR(c.correlation(), -1.0, 1e-12);
}

TEST(integer_weights_count_as_repetitions) {
    RunningStats w, r;
    w.add(3.0, 2.0);
    w.add(5.0);
    w.add(-1.0, 3.0);
    for (double x : {3.0, 3.0, 5.0, -1.0, -1.0, -1.0}) r.add(x);
    CHECK_NEAR(w.weight(), 6.0, 0.0);
    CHECK_NEAR(w.mean(), r.mean(), 1e-14);
    CHECK_NEAR(w.variance(Variance::Population), r.variance(Variance::Population), 1e-13);
    CHECK_NEAR(w.variance(Variance::Sample), r.variance(Variance::Sample), 1e-13);
}

TEST(rejects_non_finite_samples) {
    RunningStats s;
    s.add(1.0);
    int n = 0;
    try {
        s.add(std::nan(""));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        CovarianceStats c;
        c.add(1.0, INFINITY);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 2);
    CHECK_EQ(s.count(), std::size_t(1));
    CHECK_EQ(s.mean(), 1.0);
}

TEST_MAIN

