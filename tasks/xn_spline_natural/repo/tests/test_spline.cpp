#include <stdexcept>

#include "locate.hpp"
#include "mini_test.hpp"
#include "spline.hpp"
#include "tridiag.hpp"

TEST(tridiagonal_three_unknowns) {
    // [2 1 0; 1 2 1; 0 1 2] x = [4 8 8] has the solution x = [1 2 3].
    const std::vector<double> x = solve_tridiagonal({0.0, 1.0, 1.0}, {2.0, 2.0, 2.0}, {1.0, 1.0, 0.0}, {4.0, 8.0, 8.0});
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 2.0, 1e-12);
    CHECK_NEAR(x[2], 3.0, 1e-12);
}

TEST(points_on_a_line_give_that_line) {
    const Spline s = make_spline({0.0, 1.0, 2.0, 3.0}, {1.0, 3.0, 5.0, 7.0});
    for (double m : s.m) CHECK_NEAR(m, 0.0, 1e-12);
    CHECK_NEAR(spline_value(s, 0.5), 2.0, 1e-12);
    CHECK_NEAR(spline_value(s, 2.25), 5.5, 1e-12);
    CHECK_NEAR(spline_slope(s, 1.7), 2.0, 1e-12);
}

// The arch through (0, 0), (1, 1), (2, 0): S'' at the middle knot is -3.
static Spline arch() { return make_spline({0.0, 1.0, 2.0}, {0.0, 1.0, 0.0}); }

TEST(arch_second_derivatives) {
    const Spline s = arch();
    CHECK_EQ(s.m.size(), std::size_t(3));
    CHECK_NEAR(s.m[0], 0.0, 1e-12);
    CHECK_NEAR(s.m[1], -3.0, 1e-12);
    CHECK_NEAR(s.m[2], 0.0, 1e-12);
}

TEST(arch_values_between_knots) {
    const Spline s = arch();
    CHECK_NEAR(spline_value(s, 0.5), 0.6875, 1e-12);
    CHECK_NEAR(spline_value(s, 0.25), 0.3671875, 1e-12);
    CHECK_NEAR(spline_value(s, 1.5), 0.6875, 1e-12);
    CHECK_NEAR(spline_value(s, 1.75), 0.3671875, 1e-12);
}

TEST(values_at_the_knots) {
    const Spline s = make_spline({0.0, 1.0, 2.0, 3.0}, {0.0, 1.0, 0.0, 1.0});
    CHECK_NEAR(spline_value(s, 0.0), 0.0, 1e-12);
    CHECK_NEAR(spline_value(s, 1.0), 1.0, 1e-12);
    CHECK_NEAR(spline_value(s, 2.0), 0.0, 1e-12);
    CHECK_NEAR(spline_value(s, 3.0), 1.0, 1e-12);
}

TEST(zigzag_second_derivatives) {
    // 4 m1 + m2 = -12 and m1 + 4 m2 = 12.
    const Spline s = make_spline({0.0, 1.0, 2.0, 3.0}, {0.0, 1.0, 0.0, 1.0});
    CHECK_NEAR(s.m[1], -4.0, 1e-12);
    CHECK_NEAR(s.m[2], 4.0, 1e-12);
    CHECK_NEAR(spline_value(s, 1.5), 0.5, 1e-12);
}

TEST(arch_slopes) {
    const Spline s = arch();
    CHECK_NEAR(spline_slope(s, 0.0), 1.5, 1e-12);
    CHECK_NEAR(spline_slope(s, 1.0), 0.0, 1e-12);
    CHECK_NEAR(spline_slope(s, 2.0), -1.5, 1e-12);
    CHECK_NEAR(spline_slope(s, 0.5), 1.125, 1e-12);
    // Prescribing the natural spline's own end slopes gives the same curve.
    const Spline c = make_clamped_spline({0.0, 1.0, 2.0}, {0.0, 1.0, 0.0}, 1.5, -1.5);
    CHECK_NEAR(c.m[0], 0.0, 1e-12);
    CHECK_NEAR(c.m[1], -3.0, 1e-12);
    CHECK_NEAR(c.m[2], 0.0, 1e-12);
    CHECK_NEAR(spline_value(c, 0.5), 0.6875, 1e-12);
    // Flat ends instead: by symmetry m0 = m2, and 2 m0 + m1 = 6, m0 + 4 m1 + m0 = -12.
    const Spline f = make_clamped_spline({0.0, 1.0, 2.0}, {0.0, 1.0, 0.0}, 0.0, 0.0);
    CHECK_NEAR(f.m[0], 6.0, 1e-12);
    CHECK_NEAR(f.m[1], -6.0, 1e-12);
    CHECK_NEAR(f.m[2], 6.0, 1e-12);
    CHECK_NEAR(spline_slope(f, 0.0), 0.0, 1e-12);
    CHECK_NEAR(spline_value(f, 0.5), 0.5, 1e-12);
    const std::vector<double> grid = spline_resample(s, 0.0, 2.0, 5);
    CHECK_EQ(grid.size(), std::size_t(5));
    CHECK_NEAR(grid[1], 0.6875, 1e-12);
    CHECK_NEAR(grid[2], 1.0, 1e-12);
    CHECK_NEAR(grid[4], 0.0, 1e-12);
}

TEST(arch_integrals_between_knots) {
    const Spline s = arch();
    CHECK_NEAR(spline_integral(s, 0.0, 2.0), 1.25, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.0, 1.0), 0.625, 1e-12);
    CHECK_NEAR(spline_integral(s, 1.0, 2.0), 0.625, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.0, 0.5), 0.1796875, 1e-12);
}

TEST(locate_and_bad_input) {
    const std::vector<double> x{0.0, 1.0, 2.0, 3.0};
    CHECK_EQ(locate(x, 0.5), std::size_t(0));
    CHECK_EQ(locate(x, 1.0), std::size_t(1));
    CHECK_EQ(locate(x, 2.0), std::size_t(2));
    CHECK_EQ(locate(x, 2.5), std::size_t(2));
    int n = 0;
    try {
        make_spline({0.0, 1.0, 2.0}, {1.0, 2.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        make_spline({0.0}, {1.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 2);
}

TEST_MAIN

