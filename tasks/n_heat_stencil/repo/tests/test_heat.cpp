#include <cmath>

#include "heat.hpp"
#include "mini_test.hpp"

TEST(single_step_square) {
    HeatGrid g(3, 3, 1.0, 1.0, 1.0);
    g.at(1, 1) = 1.0;
    g.step(0.1);
    CHECK_NEAR(g.at(1, 1), 0.6, 1e-12);
    CHECK_NEAR(g.at(1, 0), 0.2, 1e-12);
    CHECK_NEAR(g.at(0, 1), 0.2, 1e-12);
    CHECK_NEAR(g.at(0, 0), 0.0, 1e-12);
}

TEST(fixed_side_over_many_steps) {
    HeatGrid g(5, 5, 1.0, 1.0, 1.0);
    g.fix_side(Side::Left, 1.0);
    double last = 0.0;
    for (int s = 0; s < 6; ++s) {
        g.step(0.2);
        CHECK(g.at(1, 2) > last);
        last = g.at(1, 2);
    }
    CHECK_EQ(g.at(0, 2), 1.0);
}

TEST(steady_profile_wide_grid) {
    HeatGrid g(9, 3, 1.0, 1.0, 1.0);
    g.fix_side(Side::Left, 1.0);
    g.fix_side(Side::Right, 0.0);
    g.run_until(g.stable_dt(), 1e-13, 20000);
    for (std::size_t y = 0; y < 3; ++y) {
        for (std::size_t x = 0; x < 9; ++x) CHECK_NEAR(g.at(x, y), 1.0 - double(x) / 8.0, 1e-8);
    }
}

TEST(step_reports_largest_change) {
    HeatGrid g(12, 12, 1.0, 1.0, 1.0);
    for (std::size_t y = 0; y < 12; ++y) g.at(3, y) = 1.0 + double(y);
    std::vector<double> before;
    for (std::size_t y = 0; y < 12; ++y)
        for (std::size_t x = 0; x < 12; ++x) before.push_back(g.at(x, y));
    double reported = g.step(0.1);
    double largest = 0.0;
    for (std::size_t y = 0; y < 12; ++y)
        for (std::size_t x = 0; x < 12; ++x)
            largest = std::fmax(largest, std::fabs(g.at(x, y) - before[y * 12 + x]));
    CHECK_NEAR(reported, largest, 1e-12);
}

TEST(stays_bounded_at_stable_dt) {
    HeatGrid g(8, 8, 1.0, 2.0, 1.0);
    for (std::size_t y = 0; y < 8; ++y)
        for (std::size_t x = 0; x < 8; ++x) g.at(x, y) = (x + y) % 2 ? 1.0 : -1.0;
    const double dt = g.stable_dt();
    for (int s = 0; s < 60; ++s) g.step(dt);
    for (std::size_t y = 0; y < 8; ++y)
        for (std::size_t x = 0; x < 8; ++x) CHECK(std::fabs(g.at(x, y)) <= 1.0 + 1e-9);
}

TEST_MAIN
