#include "accum.hpp"
#include "mini_test.hpp"

TEST(sum_of_binary_fractions) {
    CHECK_EQ(comp_sum({0.5, 0.25, 0.125}), 0.875);
    CHECK_EQ(comp_sum({}), 0.0);
}

TEST(sum_of_ten_tenths) {
    std::vector<double> x(10, 0.1);
    CHECK_EQ(comp_sum(x), 1.0);
}

TEST(sum_survives_a_huge_term) {
    CHECK_EQ(comp_sum({1.0, 1e100, 1.0, -1e100}), 2.0);
}

TEST(dot_recovers_lost_bits) {
    CHECK_EQ(comp_dot({1e16, 1.0, -1e16}, {1.0, 1.0, 1.0}), 1.0);
    const double e = std::ldexp(1.0, -30);
    // (1 + e)^2 - (1 + 2e) = e^2, far below the rounding of each product.
    CHECK_NEAR(comp_dot({1.0 + e, 1.0}, {1.0 + e, -(1.0 + 2.0 * e)}), std::ldexp(1.0, -60), 1e-30);
}

TEST(stats_mean_and_variance) {
    RunningStats s;
    for (double v : {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}) s.add(v);
    CHECK_EQ(s.count(), std::size_t(8));
    CHECK_NEAR(s.mean(), 5.0, 1e-12);
    CHECK_NEAR(s.population_variance(), 4.0, 1e-12);
    CHECK_NEAR(s.variance(), 32.0 / 7.0, 1e-12);
}

TEST(stats_merge_with_empty) {
    RunningStats a, b, none;
    a.add(1.5);
    a.add(2.5);
    a.add(5.0);
    a.merge(none);
    CHECK_EQ(a.count(), std::size_t(3));
    CHECK_NEAR(a.mean(), 3.0, 1e-12);
    b.merge(a);
    CHECK_EQ(b.count(), std::size_t(3));
    CHECK_NEAR(b.mean(), 3.0, 1e-12);
}

TEST_MAIN
