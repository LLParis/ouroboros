#include <stdexcept>

#include "hqr.hpp"
#include "mini_test.hpp"

static Dense filled(std::size_t m, std::size_t n, double phase) {
    Dense a(m, n);
    for (std::size_t i = 0; i < m; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            a(i, j) = std::sin(1.7 * double(i * n + j) + phase) + (i == j ? 1.5 : 0.0);
        }
    }
    return a;
}

static std::vector<double> times(const Dense& a, const std::vector<double>& x) {
    std::vector<double> y(a.rows, 0.0);
    for (std::size_t i = 0; i < a.rows; ++i) {
        for (std::size_t j = 0; j < a.cols; ++j) y[i] += a(i, j) * x[j];
    }
    return y;
}

static double dot(const std::vector<double>& x, const std::vector<double>& y) {
    double s = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) s += x[i] * y[i];
    return s;
}

static void expect_rebuilds(const Dense& a, const HouseQr& f, double eps) {
    for (std::size_t j = 0; j < a.cols; ++j) {
        std::vector<double> col(a.rows);
        for (std::size_t i = 0; i < a.rows; ++i) col[i] = f.r(i, j);
        const std::vector<double> back = f.apply_q(col);
        for (std::size_t i = 0; i < a.rows; ++i) CHECK_NEAR(back[i], a(i, j), eps);
    }
}

TEST(q_times_r_rebuilds_a) {
    const std::size_t shapes[][2] = {{2, 2}, {3, 3}, {5, 3}, {8, 4}, {12, 12}, {20, 7}};
    for (const auto& s : shapes) {
        const Dense a = filled(s[0], s[1], 0.1 * double(s[0]));
        HouseQr f(a);
        CHECK_EQ(f.rows(), s[0]);
        CHECK_EQ(f.cols(), s[1]);
        expect_rebuilds(a, f, 1e-11);
        for (std::size_t i = 0; i < s[0]; ++i) {
            for (std::size_t j = 0; j < s[1] && j < i; ++j) CHECK_EQ(f.r(i, j), 0.0);
        }
    }
}

TEST(q_is_orthogonal) {
    const Dense a = filled(9, 4, 0.6);
    HouseQr f(a);
    std::vector<double> x(9), y(9);
    for (std::size_t i = 0; i < 9; ++i) {
        x[i] = std::cos(2.0 * double(i));
        y[i] = double(i) - 3.5;
    }
    CHECK_NEAR(dot(f.apply_q(x), f.apply_q(y)), dot(x, y), 1e-11);
    CHECK_NEAR(dot(f.apply_qt(x), f.apply_qt(y)), dot(x, y), 1e-11);
    const std::vector<double> there = f.apply_qt(f.apply_q(x)), back = f.apply_q(f.apply_qt(y));
    for (std::size_t i = 0; i < 9; ++i) {
        CHECK_NEAR(there[i], x[i], 1e-12);
        CHECK_NEAR(back[i], y[i], 1e-12);
    }
    for (std::size_t j = 0; j < 4; ++j) {
        std::vector<double> col(9);
        for (std::size_t i = 0; i < 9; ++i) col[i] = a(i, j);
        const std::vector<double> qc = f.apply_qt(col);
        for (std::size_t i = 0; i < 9; ++i) CHECK_NEAR(qc[i], f.r(i, j), 1e-12);
    }
}

TEST(least_squares_meets_normal_equations) {
    const std::size_t shapes[][2] = {{8, 3}, {15, 5}, {6, 6}};
    for (const auto& s : shapes) {
        const Dense a = filled(s[0], s[1], 1.3);
        std::vector<double> b(s[0]);
        for (std::size_t i = 0; i < s[0]; ++i) b[i] = std::sin(3.0 * double(i)) + 0.25 * double(i);
        const std::vector<double> x = HouseQr(a).solve(b);
        CHECK_EQ(x.size(), s[1]);
        std::vector<double> res = times(a, x);
        for (std::size_t i = 0; i < s[0]; ++i) res[i] -= b[i];
        for (std::size_t j = 0; j < s[1]; ++j) {
            double g = 0.0;
            for (std::size_t i = 0; i < s[0]; ++i) g += a(i, j) * res[i];
            CHECK_NEAR(g, 0.0, 1e-10);
        }
    }
    const Dense a = filled(7, 3, 0.2);
    const std::vector<double> x = HouseQr(a).solve(times(a, {1.0, -2.0, 0.5}));
    CHECK_NEAR(x[0], 1.0, 1e-11);
    CHECK_NEAR(x[1], -2.0, 1e-11);
    CHECK_NEAR(x[2], 0.5, 1e-11);
}

TEST(zero_heads_and_the_sign_rule) {
    HouseQr zero_head(Dense(3, 2, {0.0, 1.0, 3.0, 1.0, 4.0, 1.0}));
    CHECK_NEAR(zero_head.r(0, 0), -5.0, 1e-12);
    HouseQr negative_head(Dense(3, 2, {-3.0, 1.0, 4.0, 1.0, 0.0, 1.0}));
    CHECK_NEAR(negative_head.r(0, 0), 5.0, 1e-12);
    const Dense a(3, 2, {2.0, 5.0, 0.0, 0.0, 0.0, 3.0});
    HouseQr later(a);
    CHECK_NEAR(later.r(1, 1), -3.0, 1e-12);
    expect_rebuilds(a, later, 1e-12);
    const std::vector<double> x = later.solve({7.0, 0.0, 3.0});
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 1.0, 1e-12);
    const Dense c(3, 3, {0.0, 2.0, 1.0, 1.0, 0.0, 3.0, 2.0, 1.0, 0.0});
    const std::vector<double> y = HouseQr(c).solve(times(c, {1.0, 2.0, 3.0}));
    CHECK_NEAR(y[0], 1.0, 1e-12);
    CHECK_NEAR(y[1], 2.0, 1e-12);
    CHECK_NEAR(y[2], 3.0, 1e-12);
}

TEST(nearly_aligned_column_keeps_its_digits) {
    const Dense a(3, 2, {1.0, 1.0, 1e-10, 0.0, 0.0, 1e-10});
    HouseQr f(a);
    CHECK_NEAR(f.r(0, 0), -1.0, 1e-12);
    std::vector<double> col(3);
    for (std::size_t i = 0; i < 3; ++i) col[i] = f.r(i, 0);
    const std::vector<double> back = f.apply_q(col);
    CHECK_NEAR(back[0], 1.0, 1e-14);
    CHECK_NEAR(back[1], 1e-10, 1e-20);
    CHECK_NEAR(back[2], 0.0, 1e-20);
    const std::vector<double> x = f.solve({2.0, 1e-10, 1e-10});
    CHECK_NEAR(x[0], 1.0, 1e-4);
    CHECK_NEAR(x[1], 1.0, 1e-4);
}

TEST(zero_column_is_skipped) {
    const Dense a(4, 3, {1.0, 0.0, 2.0, 1.0, 0.0, 3.0, 1.0, 0.0, 5.0, 1.0, 0.0, 7.0});
    HouseQr f(a);
    for (std::size_t i = 0; i < 4; ++i) {
        for (std::size_t j = 0; j < 3; ++j) CHECK(std::isfinite(f.r(i, j)));
    }
    CHECK_EQ(f.r(1, 1), 0.0);
    CHECK_EQ(f.rank(), std::size_t(2));
    expect_rebuilds(a, f, 1e-12);
    int threw = 0;
    try {
        f.solve({1.0, 2.0, 3.0, 4.0});
    } catch (const std::domain_error&) {
        ++threw;
    }
    CHECK_EQ(threw, 1);
    HouseQr nothing(Dense(3, 2));
    CHECK_EQ(nothing.rank(), std::size_t(0));
    CHECK_EQ(nothing.r(0, 0), 0.0);
    CHECK_EQ(nothing.r(1, 1), 0.0);
    const std::vector<double> same = nothing.apply_qt({1.0, 2.0, 3.0});
    CHECK_EQ(same[0], 1.0);
    CHECK_EQ(same[2], 3.0);
}

TEST(triangular_input_is_left_alone) {
    const Dense a(3, 3, {2.0, 1.0, -1.0, 0.0, -3.0, 4.0, 0.0, 0.0, 0.5});
    HouseQr f(a);
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j) CHECK_EQ(f.r(i, j), a(i, j));
    }
    const std::vector<double> b{1.0, -2.0, 3.0};
    const std::vector<double> qb = f.apply_qt(b);
    for (std::size_t i = 0; i < 3; ++i) CHECK_EQ(qb[i], b[i]);
    HouseQr tall(Dense(4, 2, {-7.0, 2.0, 0.0, 5.0, 0.0, 0.0, 0.0, 0.0}));
    CHECK_EQ(tall.r(0, 0), -7.0);
    CHECK_EQ(tall.r(0, 1), 2.0);
    CHECK_EQ(tall.r(1, 1), 5.0);
}

TEST(rank_does_not_depend_on_scale) {
    const std::vector<double> full{2.0, 1.0, 0.0, 1.0, 3.0, 1.0, 0.0, 1.0, 4.0, 1.0, 0.0, 1.0};
    for (double scale : {1e-20, 1.0, 1e20}) {
        Dense a(4, 3, full);
        for (double& v : a.a) v *= scale;
        HouseQr f(a);
        CHECK_EQ(f.rank(), std::size_t(3));
        std::vector<double> b = times(a, {1.0, 2.0, -1.0});
        const std::vector<double> x = f.solve(b);
        CHECK_NEAR(x[0], 1.0, 1e-10);
        CHECK_NEAR(x[1], 2.0, 1e-10);
        CHECK_NEAR(x[2], -1.0, 1e-10);
        Dense dep = a;
        for (std::size_t i = 0; i < 4; ++i) dep(i, 2) = dep(i, 0) + 2.0 * dep(i, 1);
        HouseQr g(dep);
        CHECK_EQ(g.rank(), std::size_t(2));
        int threw = 0;
        try {
            g.solve(b);
        } catch (const std::domain_error&) {
            ++threw;
        }
        CHECK_EQ(threw, 1);
    }
}

template <class Fn>
static int rejects(Fn fn) {
    try {
        fn();
    } catch (const std::invalid_argument&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(rejects_bad_shapes_and_lengths) {
    int n = 0;
    n += rejects([] { HouseQr f(Dense(2, 3)); });
    n += rejects([] { HouseQr f(Dense(3, 0)); });
    n += rejects([] { HouseQr f(Dense(3, 2, {1.0, 2.0, 3.0})); });
    HouseQr f(Dense(3, 2, {1.0, 0.0, 0.0, 1.0, 1.0, 1.0}));
    n += rejects([&] { f.apply_qt({1.0, 2.0}); });
    n += rejects([&] { f.apply_q({1.0, 2.0, 3.0, 4.0}); });
    n += rejects([&] { f.solve({1.0, 2.0}); });
    CHECK_EQ(n, 6);
}

TEST_MAIN
