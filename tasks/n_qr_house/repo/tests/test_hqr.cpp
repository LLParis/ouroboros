#include "hqr.hpp"
#include "mini_test.hpp"

TEST(solves_square_system) {
    Dense a(2, 2, {3.0, 1.0, 4.0, 2.0});
    std::vector<double> x = HouseQr(a).solve({5.0, 8.0});
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 2.0, 1e-12);
}

TEST(r_is_upper_triangular) {
    Dense a(3, 2, {3.0, 1.0, 4.0, 2.0, 0.0, 2.0});
    HouseQr f(a);
    CHECK_NEAR(f.r(0, 0), -5.0, 1e-12);
    CHECK_NEAR(f.r(0, 1), -2.2, 1e-12);
    CHECK_NEAR(std::fabs(f.r(1, 1)), std::sqrt(4.16), 1e-12);
    CHECK_EQ(f.r(1, 0), 0.0);
    CHECK_EQ(f.rank(), std::size_t(2));
}

TEST(least_squares_line_fit) {
    // Fit y = c0 + c1 * t through (0, 1), (1, 3), (2, 4), (3, 8).
    Dense a(4, 2, {1.0, 0.0, 1.0, 1.0, 1.0, 2.0, 1.0, 3.0});
    std::vector<double> c = HouseQr(a).solve({1.0, 3.0, 4.0, 8.0});
    CHECK_NEAR(c[0], 0.7, 1e-12);
    CHECK_NEAR(c[1], 2.2, 1e-12);
}

TEST(zero_in_the_corner) {
    Dense a(2, 2, {0.0, 2.0, 4.0, 1.0});
    std::vector<double> x = HouseQr(a).solve({6.0, 7.0});
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 3.0, 1e-12);
}

TEST(qt_keeps_length_square) {
    Dense a(3, 3, {2.0, -1.0, 0.5, 1.0, 3.0, -2.0, -1.5, 0.25, 4.0});
    std::vector<double> y = HouseQr(a).apply_qt({1.0, -2.0, 3.0});
    CHECK_NEAR(y[0] * y[0] + y[1] * y[1] + y[2] * y[2], 14.0, 1e-11);
}

TEST(single_column_round_trip) {
    Dense a(3, 1, {1.0, 2.0, 2.0});
    HouseQr f(a);
    CHECK_NEAR(f.r(0, 0), -3.0, 1e-12);
    std::vector<double> qa = f.apply_qt({1.0, 2.0, 2.0});
    CHECK_NEAR(qa[0], -3.0, 1e-12);
    CHECK_NEAR(qa[1], 0.0, 1e-12);
    CHECK_NEAR(qa[2], 0.0, 1e-12);
    const std::vector<double> b{0.5, -1.0, 2.5};
    std::vector<double> back = f.apply_q(f.apply_qt(b));
    for (std::size_t i = 0; i < 3; ++i) CHECK_NEAR(back[i], b[i], 1e-12);
}

TEST_MAIN
