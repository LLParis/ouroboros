#include <cmath>
#include <limits>
#include <stdexcept>

#include "locate.hpp"
#include "mini_test.hpp"
#include "spline.hpp"
#include "tridiag.hpp"

using Vec = std::vector<double>;

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

// Second derivatives from the defining conditions, by dense elimination in
// extended precision.
static Vec reference_m(const Vec& x, const Vec& y) {
    const std::size_t n = x.size();
    std::vector<std::vector<long double>> a(n, std::vector<long double>(n + 1, 0.0L));
    a[0][0] = 1.0L;
    a[n - 1][n - 1] = 1.0L;
    for (std::size_t i = 1; i + 1 < n; ++i) {
        const long double hl = static_cast<long double>(x[i]) - x[i - 1];
        const long double hr = static_cast<long double>(x[i + 1]) - x[i];
        a[i][i - 1] = hl;
        a[i][i] = 2.0L * (hl + hr);
        a[i][i + 1] = hr;
        a[i][n] = 6.0L * ((static_cast<long double>(y[i + 1]) - y[i]) / hr - (static_cast<long double>(y[i]) - y[i - 1]) / hl);
    }
    for (std::size_t k = 0; k < n; ++k) {
        for (std::size_t r = k + 1; r < n; ++r) {
            const long double f = a[r][k] / a[k][k];
            for (std::size_t c = k; c <= n; ++c) a[r][c] -= f * a[k][c];
        }
    }
    Vec m(n);
    for (std::size_t k = n; k-- > 0;) {
        long double sum = a[k][n];
        for (std::size_t c = k + 1; c < n; ++c) sum -= a[k][c] * m[c];
        m[k] = static_cast<double>(sum / a[k][k]);
    }
    return m;
}

// Value and slope on segment i from the reference second derivatives.
static double reference_value(const Vec& x, const Vec& y, const Vec& m, std::size_t i, double t) {
    const long double h = static_cast<long double>(x[i + 1]) - x[i];
    const long double a = (x[i + 1] - static_cast<long double>(t)) / h, b = (static_cast<long double>(t) - x[i]) / h;
    return static_cast<double>(a * y[i] + b * y[i + 1] + ((a * a * a - a) * m[i] + (b * b * b - b) * m[i + 1]) * h * h / 6.0L);
}

static double reference_slope(const Vec& x, const Vec& y, const Vec& m, std::size_t i, double t) {
    const long double h = static_cast<long double>(x[i + 1]) - x[i];
    const long double a = (x[i + 1] - static_cast<long double>(t)) / h, b = (static_cast<long double>(t) - x[i]) / h;
    return static_cast<double>((static_cast<long double>(y[i + 1]) - y[i]) / h - (3.0L * a * a - 1.0L) / 6.0L * h * m[i] +
                               (3.0L * b * b - 1.0L) / 6.0L * h * m[i + 1]);
}

static const Vec kX{-1.0, -0.4, 0.1, 0.35, 1.2, 2.0, 2.25, 3.5};
static const Vec kY{0.3, -0.8, 0.5, 0.9, -0.2, 0.4, 1.1, -0.6};

TEST(uneven_knots_match_the_definition) {
    const Spline s = make_spline(kX, kY);
    const Vec m = reference_m(kX, kY);
    CHECK_EQ(s.m.size(), kX.size());
    for (std::size_t i = 0; i < m.size(); ++i) CHECK_NEAR(s.m[i], m[i], 1e-10);
    CHECK_EQ(s.m.front(), 0.0);
    CHECK_EQ(s.m.back(), 0.0);
    for (std::size_t i = 0; i + 1 < kX.size(); ++i) {
        for (int q = 0; q <= 8; ++q) {
            const double t = kX[i] + (kX[i + 1] - kX[i]) * q / 8.0;
            CHECK_NEAR(spline_value(s, t), reference_value(kX, kY, m, i, t), 1e-10);
            if (q > 0 && q < 8) CHECK_NEAR(spline_slope(s, t), reference_slope(kX, kY, m, i, t), 1e-10);
        }
    }
}

TEST(uneven_three_points_by_hand) {
    // Knots 0, 1, 3: 6 m1 = 6 * ((0 - 1) / 2 - (1 - 0) / 1), so m1 = -1.5.
    const Spline s = make_spline({0.0, 1.0, 3.0}, {0.0, 1.0, 0.0});
    CHECK_NEAR(s.m[1], -1.5, 1e-12);
    CHECK_NEAR(spline_value(s, 2.0), 0.875, 1e-12);
    CHECK_NEAR(spline_value(s, 0.5), 0.59375, 1e-12);
    CHECK_NEAR(spline_slope(s, 0.0), 1.25, 1e-12);
    CHECK_NEAR(spline_slope(s, 3.0), -1.0, 1e-12);
    CHECK_NEAR(spline_slope(s, 1.0), 0.5, 1e-12);
}

TEST(equal_spacing_other_than_one) {
    // The arch scaled to knots 0, 0.5, 1: m1 = -12.
    const Spline s = make_spline({0.0, 0.5, 1.0}, {0.0, 1.0, 0.0});
    CHECK_NEAR(s.m[1], -12.0, 1e-12);
    CHECK_NEAR(spline_value(s, 0.25), 0.6875, 1e-12);
    CHECK_NEAR(spline_slope(s, 0.0), 3.0, 1e-12);
    CHECK_NEAR(spline_slope(s, 0.25), 2.25, 1e-12);
    CHECK_NEAR(spline_slope(s, 1.0), -3.0, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.0, 1.0), 0.625, 1e-12);
    const Spline wide = make_spline({0.0, 4.0, 8.0}, {0.0, 1.0, 0.0});
    CHECK_NEAR(wide.m[1], -0.1875, 1e-12);
    CHECK_NEAR(spline_slope(wide, 0.0), 0.375, 1e-12);
    CHECK_NEAR(spline_value(wide, 2.0), 0.6875, 1e-12);
}

TEST(continuation_outside_the_knots_is_straight) {
    const Spline s = make_spline({0.0, 1.0, 2.0}, {0.0, 1.0, 0.0});
    CHECK_NEAR(spline_value(s, -1.0), -1.5, 1e-12);
    CHECK_NEAR(spline_value(s, -4.0), -6.0, 1e-12);
    CHECK_NEAR(spline_value(s, 3.0), -1.5, 1e-12);
    CHECK_NEAR(spline_value(s, 12.0), -15.0, 1e-12);
    CHECK_NEAR(spline_slope(s, -7.0), 1.5, 1e-12);
    CHECK_NEAR(spline_slope(s, 2.5), -1.5, 1e-12);
    const Spline u = make_spline(kX, kY);
    const double left = spline_slope(u, kX.front()), right = spline_slope(u, kX.back());
    CHECK_NEAR(spline_value(u, -3.0), kY.front() + left * -2.0, 1e-10);
    CHECK_NEAR(spline_value(u, 5.0), kY.back() + right * 1.5, 1e-10);
    CHECK_NEAR(spline_slope(u, -3.0), left, 1e-12);
    CHECK_NEAR(spline_slope(u, 5.0), right, 1e-12);
}

TEST(spline_is_smooth_at_the_knots) {
    const Spline s = make_spline(kX, kY);
    for (std::size_t i = 0; i < kX.size(); ++i) {
        CHECK_NEAR(spline_value(s, kX[i]), kY[i], 1e-12);
        if (i == 0 || i + 1 == kX.size()) continue;
        const double d = 1e-7;
        CHECK_NEAR(spline_value(s, kX[i] - d), spline_value(s, kX[i] + d), 1e-5);
        CHECK_NEAR(spline_slope(s, kX[i] - d), spline_slope(s, kX[i] + d), 1e-5);
        // Second derivative from both sides, by differences of the slope.
        const double e = 1e-4;
        const double before = (spline_slope(s, kX[i]) - spline_slope(s, kX[i] - e)) / e;
        const double after = (spline_slope(s, kX[i] + e) - spline_slope(s, kX[i])) / e;
        CHECK_NEAR(before, s.m[i], 5e-2);
        CHECK_NEAR(after, s.m[i], 5e-2);
    }
}

TEST(integrals_between_arbitrary_limits) {
    const Spline s = make_spline({0.0, 1.0, 2.0}, {0.0, 1.0, 0.0});
    CHECK_NEAR(spline_integral(s, 0.5, 1.0), 0.4453125, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.5, 1.5), 0.890625, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.25, 0.5), 0.1796875 - 0.04638671875, 1e-12);
    CHECK_NEAR(spline_integral(s, 1.5, 2.0), 0.1796875, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.7, 0.7), 0.0, 1e-15);
    // Additivity over a split point on uneven knots.
    const Spline u = make_spline(kX, kY);
    const double whole = spline_integral(u, -0.7, 3.1);
    CHECK_NEAR(spline_integral(u, -0.7, 0.2) + spline_integral(u, 0.2, 1.9) + spline_integral(u, 1.9, 3.1), whole, 1e-10);
    // Against Simpson's rule with many panels.
    double simpson = 0.0;
    const int panels = 4000;
    const double a = -0.7, b = 3.1, w = (b - a) / panels;
    for (int p = 0; p < panels; ++p) {
        const double l = a + w * p;
        simpson += w / 6.0 * (spline_value(u, l) + 4.0 * spline_value(u, l + w / 2.0) + spline_value(u, l + w));
    }
    CHECK_NEAR(whole, simpson, 1e-8);
}

TEST(integrals_reversed_and_outside_the_knots) {
    const Spline s = make_spline({0.0, 1.0, 2.0}, {0.0, 1.0, 0.0});
    CHECK_NEAR(spline_integral(s, 2.0, 0.0), -1.25, 1e-12);
    CHECK_NEAR(spline_integral(s, 1.5, 0.5), -0.890625, 1e-12);
    CHECK_NEAR(spline_integral(s, -1.0, 0.0), -0.75, 1e-12);
    CHECK_NEAR(spline_integral(s, 2.0, 4.0), -3.0, 1e-12);
    CHECK_NEAR(spline_integral(s, -1.0, 4.0), -2.5, 1e-12);
    CHECK_NEAR(spline_integral(s, 3.0, 4.0), -2.25, 1e-12);
    CHECK_NEAR(spline_integral(s, -2.0, -1.0), -2.25, 1e-12);
    CHECK_NEAR(spline_integral(s, 4.0, -1.0), 2.5, 1e-12);
    CHECK_NEAR(spline_integral(s, 2.5, 1.5), -(0.1796875 - 0.1875), 1e-12);
}

TEST(two_points_make_a_line) {
    const Spline s = make_spline({1.0, 3.0}, {2.0, 6.0});
    CHECK_EQ(s.m.size(), std::size_t(2));
    CHECK_EQ(s.m[0], 0.0);
    CHECK_EQ(s.m[1], 0.0);
    CHECK_NEAR(spline_value(s, 2.0), 4.0, 1e-12);
    CHECK_NEAR(spline_value(s, 0.0), 0.0, 1e-12);
    CHECK_NEAR(spline_value(s, 5.0), 10.0, 1e-12);
    CHECK_NEAR(spline_slope(s, 1.5), 2.0, 1e-12);
    CHECK_NEAR(spline_slope(s, 9.0), 2.0, 1e-12);
    CHECK_NEAR(spline_integral(s, 1.0, 3.0), 8.0, 1e-12);
    CHECK_NEAR(spline_integral(s, 0.0, 4.0), 16.0, 1e-12);
}

TEST(bad_data_is_rejected) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += throws<std::invalid_argument>([] { make_spline({0.0, 1.0, 1.0, 2.0}, {0.0, 1.0, 2.0, 3.0}); });
    n += throws<std::invalid_argument>([] { make_spline({0.0, 0.0}, {0.0, 1.0}); });
    n += throws<std::invalid_argument>([] { make_spline({0.0, 2.0, 1.0}, {0.0, 1.0, 2.0}); });
    n += throws<std::invalid_argument>([&] { make_spline({0.0, nan, 1.0}, {0.0, 1.0, 2.0}); });
    n += throws<std::invalid_argument>([&] { make_spline({0.0, 1.0, inf}, {0.0, 1.0, 2.0}); });
    n += throws<std::invalid_argument>([&] { make_spline({0.0, 1.0, 2.0}, {0.0, nan, 2.0}); });
    n += throws<std::invalid_argument>([] { make_spline({}, {}); });
    n += throws<std::invalid_argument>([] { make_spline({1.0}, {1.0}); });
    n += throws<std::invalid_argument>([] { make_spline({1.0, 2.0}, {1.0, 2.0, 3.0}); });
    CHECK_EQ(n, 9);
}

TEST(clamped_spline_reproduces_a_cubic) {
    // p(t) = t^3 - 2 t^2 + 0.5 t + 1 on uneven knots, with its own end slopes.
    auto p = [](double t) { return ((t - 2.0) * t + 0.5) * t + 1.0; };
    auto dp = [](double t) { return (3.0 * t - 4.0) * t + 0.5; };
    Vec y(kX.size());
    for (std::size_t i = 0; i < kX.size(); ++i) y[i] = p(kX[i]);
    const Spline s = make_clamped_spline(kX, y, dp(kX.front()), dp(kX.back()));
    for (std::size_t i = 0; i < kX.size(); ++i) CHECK_NEAR(s.m[i], 6.0 * kX[i] - 4.0, 1e-9);
    for (int q = 0; q <= 90; ++q) {
        const double t = -1.0 + 4.5 * q / 90.0;
        CHECK_NEAR(spline_value(s, t), p(t), 1e-9);
        CHECK_NEAR(spline_slope(s, t), dp(t), 1e-9);
    }
    auto P = [](double t) { return (((t / 4.0 - 2.0 / 3.0) * t + 0.25) * t + 1.0) * t; };
    CHECK_NEAR(spline_integral(s, -0.3, 2.9), P(2.9) - P(-0.3), 1e-9);
    // Outside the knots the continuation is straight, with the prescribed slopes.
    CHECK_NEAR(spline_value(s, -2.0), p(-1.0) - dp(-1.0), 1e-9);
    CHECK_NEAR(spline_value(s, 4.5), p(3.5) + dp(3.5), 1e-9);
    const Spline two = make_clamped_spline({0.0, 2.0}, {0.0, 8.0}, 0.0, 12.0);  // t^3
    CHECK_NEAR(spline_value(two, 1.0), 1.0, 1e-12);
    CHECK_NEAR(two.m[1], 12.0, 1e-12);
    const Vec grid = spline_resample(s, 3.5, -1.0, 4);
    CHECK_EQ(grid.size(), std::size_t(4));
    CHECK_NEAR(grid[0], p(3.5), 1e-9);
    CHECK_NEAR(grid[1], p(2.0), 1e-9);
    CHECK_NEAR(grid[2], p(0.5), 1e-9);
    CHECK_EQ(grid[3], spline_value(s, -1.0));
    CHECK(spline_resample(s, 0.0, 1.0, 0).empty());
    CHECK_EQ(spline_resample(s, 0.5, 9.0, 1).size(), std::size_t(1));
    CHECK_NEAR(spline_resample(s, 0.5, 9.0, 1)[0], p(0.5), 1e-9);
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += throws<std::invalid_argument>([&] { make_clamped_spline({0.0, 1.0}, {0.0, 1.0}, inf, 0.0); });
    n += throws<std::invalid_argument>([&] { make_clamped_spline({0.0, 0.0}, {0.0, 1.0}, 0.0, 0.0); });
    n += throws<std::invalid_argument>([&] { make_clamped_spline({0.0}, {0.0}, 0.0, 0.0); });
    CHECK_EQ(n, 3);
}

TEST(tridiagonal_general_systems) {
    const Vec lower{9.0, 1.0, -2.0, 0.5, 3.0}, diag{4.0, -5.0, 6.0, 3.0, -7.0}, upper{1.0, 2.0, -1.0, 1.5, 9.0};
    const Vec want{1.0, -2.0, 3.0, 0.5, -1.5};
    Vec rhs(5);
    for (std::size_t i = 0; i < 5; ++i) {
        rhs[i] = diag[i] * want[i];
        if (i > 0) rhs[i] += lower[i] * want[i - 1];
        if (i < 4) rhs[i] += upper[i] * want[i + 1];
    }
    const Vec x = solve_tridiagonal(lower, diag, upper, rhs);
    for (std::size_t i = 0; i < 5; ++i) CHECK_NEAR(x[i], want[i], 1e-12);
    const Vec one = solve_tridiagonal({7.0}, {4.0}, {7.0}, {10.0});
    CHECK_EQ(one.size(), std::size_t(1));
    CHECK_NEAR(one[0], 2.5, 1e-12);
    const Vec two = solve_tridiagonal({0.0, 1.0}, {2.0, 3.0}, {1.0, 0.0}, {4.0, 7.0});
    CHECK_NEAR(two[0], 1.0, 1e-12);
    CHECK_NEAR(two[1], 2.0, 1e-12);
    int n = 0;
    n += throws<std::invalid_argument>([] { solve_tridiagonal({}, {}, {}, {}); });
    n += throws<std::invalid_argument>([] { solve_tridiagonal({0.0}, {1.0, 2.0}, {0.0, 0.0}, {1.0, 1.0}); });
    n += throws<std::invalid_argument>([] { solve_tridiagonal({0.0, 0.0}, {1.0, 2.0}, {0.0, 0.0}, {1.0}); });
    n += throws<std::domain_error>([] { solve_tridiagonal({0.0, 1.0}, {0.0, 2.0}, {1.0, 0.0}, {1.0, 1.0}); });
    n += throws<std::domain_error>([] { solve_tridiagonal({0.0, 2.0}, {1.0, 2.0}, {1.0, 0.0}, {1.0, 1.0}); });
    CHECK_EQ(n, 5);
}

TEST(locate_conventions) {
    const Vec x{-1.0, 0.0, 0.5, 2.0, 4.0};
    CHECK_EQ(locate(x, -5.0), std::size_t(0));
    CHECK_EQ(locate(x, -1.0), std::size_t(0));
    CHECK_EQ(locate(x, -0.5), std::size_t(0));
    CHECK_EQ(locate(x, 0.0), std::size_t(1));
    CHECK_EQ(locate(x, 0.5), std::size_t(2));
    CHECK_EQ(locate(x, std::nextafter(0.5, 0.0)), std::size_t(1));
    CHECK_EQ(locate(x, 2.0), std::size_t(3));
    CHECK_EQ(locate(x, 3.0), std::size_t(3));
    CHECK_EQ(locate(x, 4.0), std::size_t(3));
    CHECK_EQ(locate(x, 100.0), std::size_t(3));
    CHECK_EQ(locate({1.0, 2.0}, 1.0), std::size_t(0));
    CHECK_EQ(locate({1.0, 2.0}, 2.0), std::size_t(0));
    CHECK_EQ(locate({1.0, 2.0}, 0.0), std::size_t(0));
    CHECK_EQ(throws<std::invalid_argument>([] { locate({1.0}, 1.0); }), 1);
    CHECK_EQ(throws<std::invalid_argument>([] { locate({}, 1.0); }), 1);
}

TEST(sine_is_reproduced_accurately) {
    // sin'' vanishes at 0 and pi, so the natural end conditions are exact.
    const double pi = std::acos(-1.0);
    Vec x(21), y(21);
    for (std::size_t i = 0; i < 21; ++i) {
        x[i] = pi * double(i) / 20.0;
        y[i] = std::sin(x[i]);
    }
    y[20] = 0.0;
    const Spline s = make_spline(x, y);
    for (int q = 0; q <= 400; ++q) {
        const double t = pi * q / 400.0;
        CHECK_NEAR(spline_value(s, t), std::sin(t), 2e-5);
        CHECK_NEAR(spline_slope(s, t), std::cos(t), 1e-3);
    }
    CHECK_NEAR(spline_integral(s, 0.0, pi), 2.0, 2e-5);
    CHECK_NEAR(spline_integral(s, 0.3, 1.1), std::cos(0.3) - std::cos(1.1), 2e-5);
    CHECK_NEAR(s.m[10], -1.0, 5e-3);
}

TEST_MAIN

