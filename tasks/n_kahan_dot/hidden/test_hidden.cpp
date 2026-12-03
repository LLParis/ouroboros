#include <stdexcept>

#include "accum.hpp"
#include "mini_test.hpp"

// Exactly representable values with 40-bit mantissas and scattered exponents,
// magnitude below 2^14.
static std::vector<double> scattered(std::size_t n, unsigned long long seed) {
    std::vector<double> v(n);
    unsigned long long s = seed;
    for (std::size_t i = 0; i < n; ++i) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        const long long mant = static_cast<long long>(s >> 24) - (1LL << 39);
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        const int exp2 = -25 - static_cast<int>((s >> 40) % 21ULL);
        v[i] = std::ldexp(static_cast<double>(mant), exp2);
    }
    return v;
}

TEST(sum_small_terms_between_giants) {
    CHECK_EQ(comp_sum({1e100, 1.0, -1e100}), 1.0);
    CHECK_EQ(comp_sum({1e16, 1.0, 1.0, -1e16}), 2.0);
    CHECK_NEAR(comp_sum({1.0, 1e100, 1.0, -1e100, 0.001}), 2.001, 1e-15);
    CHECK_NEAR(comp_sum({0.25, -3e200, 1e-5, 3e200, 0.5}), 0.75001, 1e-15);
}

TEST(sum_cancelling_pairs_leave_small_terms) {
    const std::vector<double> big = scattered(300, 17);
    std::vector<double> x;
    for (std::size_t i = 0; i < 300; ++i) {
        x.push_back(big[i]);
        if (i % 3 == 0) x.push_back(std::ldexp(1.0, -30));
    }
    for (std::size_t i = 300; i-- > 0;) x.push_back(-big[(i * 7) % 300]);
    x.push_back(0.375);
    CHECK_NEAR(comp_sum(x), 0.375 + 100.0 * std::ldexp(1.0, -30), 1e-13);
}

TEST(sum_long_run_of_tenths) {
    std::vector<double> x(1000000, 0.1);
    CHECK_NEAR(comp_sum(x), 100000.0, 1e-10);
}

TEST(dot_growing_terms) {
    CHECK_EQ(comp_dot({1.0, 1e16, -1e16}, {1.0, 1.0, 1.0}), 1.0);
    CHECK_NEAR(comp_dot({0.1, 1e20, -1e20}, {0.1, 3.0, 3.0}), 0.1 * 0.1, 1e-16);
    const double huge = std::ldexp(1.0, 500);
    CHECK_NEAR(comp_dot({0.5, -huge, 1e-3, huge}, {0.5, huge, 2.0, huge}), 0.252, 1e-15);
}

TEST(dot_cancelling_pairs_with_inexact_products) {
    const std::vector<double> u = scattered(200, 5), w = scattered(200, 99);
    std::vector<double> a, b;
    for (std::size_t i = 0; i < 200; ++i) {
        a.push_back(u[i]);
        b.push_back(w[i]);
    }
    a.push_back(3.0);
    b.push_back(0.25);
    for (std::size_t i = 200; i-- > 0;) {
        const std::size_t j = (i * 11) % 200;
        a.push_back(-u[j]);
        b.push_back(w[j]);
    }
    a.push_back(std::ldexp(1.0, -15));
    b.push_back(std::ldexp(1.0, -15));
    CHECK_NEAR(comp_dot(a, b), 0.75 + std::ldexp(1.0, -30), 1e-13);
}

TEST(dot_checks_lengths_and_empties) {
    int threw = 0;
    try {
        comp_dot({1.0, 2.0}, {1.0});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    try {
        comp_dot({}, {1.0});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 2);
    CHECK_EQ(comp_dot({}, {}), 0.0);
    CHECK_EQ(comp_dot({1.5, -2.0}, {2.0, 0.25}), 2.5);
}

TEST(stats_large_offset) {
    RunningStats s;
    for (double d : {4.0, 7.0, 13.0, 16.0}) s.add(1e9 + d);
    CHECK_NEAR(s.mean(), 1e9 + 10.0, 1e-6);
    CHECK_NEAR(s.variance(), 30.0, 1e-6);
    CHECK_NEAR(s.population_variance(), 22.5, 1e-6);
}

TEST(stats_merge_matches_one_stream) {
    const std::vector<double> data{3.0, -1.5, 8.25, 0.5, 12.0, 7.75, -4.0, 2.0, 9.5, 6.5};
    double mean = 0.0, ss = 0.0;
    for (double v : data) mean += v / 10.0;
    for (double v : data) ss += (v - mean) * (v - mean);
    for (std::size_t cut : {1u, 3u, 5u, 9u}) {
        RunningStats left, right;
        for (std::size_t i = 0; i < data.size(); ++i) (i < cut ? left : right).add(data[i]);
        left.merge(right);
        CHECK_EQ(left.count(), std::size_t(10));
        CHECK_NEAR(left.mean(), mean, 1e-12);
        CHECK_NEAR(left.variance(), ss / 9.0, 1e-11);
        CHECK_NEAR(left.population_variance(), ss / 10.0, 1e-11);
    }
    RunningStats a, b, c;
    for (double v : {10.0, 12.0}) a.add(v);
    for (double v : {20.0, 22.0, 24.0}) b.add(v);
    c.add(-5.0);
    a.merge(b);
    a.merge(c);
    CHECK_NEAR(a.mean(), 83.0 / 6.0, 1e-12);
    CHECK_NEAR(a.variance(), 3485.0 / 30.0, 1e-11);
}

TEST(stats_small_counts) {
    RunningStats s;
    CHECK_EQ(s.count(), std::size_t(0));
    CHECK_EQ(s.mean(), 0.0);
    CHECK_EQ(s.variance(), 0.0);
    CHECK_EQ(s.population_variance(), 0.0);
    s.add(42.5);
    CHECK_EQ(s.mean(), 42.5);
    CHECK_EQ(s.variance(), 0.0);
    CHECK_EQ(s.population_variance(), 0.0);
    s.add(40.5);
    CHECK_NEAR(s.variance(), 2.0, 1e-12);
    CHECK_NEAR(s.population_variance(), 1.0, 1e-12);
    RunningStats empty, other;
    empty.merge(other);
    CHECK_EQ(empty.count(), std::size_t(0));
    CHECK_EQ(empty.variance(), 0.0);
}

TEST_MAIN
