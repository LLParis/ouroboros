#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "gk15.hpp"
#include "mini_test.hpp"
#include "quad.hpp"

static const double kPi = std::acos(-1.0);
static const double kInf = std::numeric_limits<double>::infinity();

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

static double inv_sqrt(double x) { return 1.0 / std::sqrt(x); }

TEST(rule_exactness_by_degree) {
    for (int d = 0; d <= 22; ++d) {
        auto f = [d](double x) { return std::pow(x, d); };
        const RuleResult r = gk15(f, -0.5, 1.0);
        const double exact = (std::pow(1.0, d + 1) - std::pow(-0.5, d + 1)) / double(d + 1);
        CHECK_NEAR(r.value, exact, 1e-14);
        if (d <= 13) CHECK_NEAR(r.gauss, exact, 1e-14);
        CHECK_EQ(r.error, std::fabs(r.value - r.gauss));
    }
    const RuleResult r14 = gk15([](double x) { return std::pow(x, 14); }, -1.0, 1.0);
    CHECK_NEAR(r14.value, 2.0 / 15.0, 1e-15);
    CHECK(r14.error > 1e-6);
    CHECK(r14.error < 1e-3);
}

TEST(reversed_limits_negate) {
    auto f = [](double x) { return std::cos(x) + x * x; };
    const QuadResult up = integrate(f, 0.0, 2.0), down = integrate(f, 2.0, 0.0);
    CHECK_NEAR(down.value, -up.value, 1e-15);
    CHECK(down.converged);
    CHECK_EQ(down.intervals, up.intervals);
    CHECK_EQ(down.evaluations, up.evaluations);
    CHECK_NEAR(down.error, up.error, 1e-20);
    const QuadResult back = integrate([](double x) { return std::exp(-x); }, kInf, 0.0);
    CHECK_NEAR(back.value, -1.0, 1e-9);
    const QuadResult sing = integrate(inv_sqrt, 1.0, 0.0);
    CHECK_NEAR(sing.value, -2.0, 1e-9);
}

TEST(empty_range_calls_nothing) {
    int calls = 0;
    auto f = [&](double x) {
        ++calls;
        return 1.0 / (x - 2.0);
    };
    const RuleResult r = gk15(f, 2.0, 2.0);
    CHECK_EQ(calls, 0);
    CHECK_EQ(r.value, 0.0);
    CHECK_EQ(r.gauss, 0.0);
    const QuadResult q = integrate(f, 2.0, 2.0);
    CHECK_EQ(calls, 0);
    CHECK_EQ(q.value, 0.0);
    CHECK_EQ(q.error, 0.0);
    CHECK_EQ(q.intervals, std::size_t(0));
    CHECK_EQ(q.evaluations, std::size_t(0));
    CHECK(q.converged);
}

TEST(negative_half_line) {
    const QuadResult a = integrate([](double x) { return std::exp(x); }, -kInf, 0.0);
    CHECK(a.converged);
    CHECK_NEAR(a.value, 1.0, 1e-9);
    const QuadResult b = integrate([](double x) { return std::exp(x); }, -kInf, 1.0);
    CHECK_NEAR(b.value, std::exp(1.0), 1e-9);
    const QuadResult c = integrate([](double x) { return 1.0 / (x * x); }, -kInf, -2.0);
    CHECK_NEAR(c.value, 0.5, 1e-9);
}

TEST(whole_line) {
    const QuadResult a = integrate([](double x) { return 1.0 / (1.0 + x * x); }, -kInf, kInf);
    CHECK(a.converged);
    CHECK_NEAR(a.value, kPi, 1e-9);
    const QuadResult b = integrate([](double x) { return std::exp(-x * x); }, -kInf, kInf);
    CHECK_NEAR(b.value, std::sqrt(kPi), 1e-9);
    const QuadResult c = integrate([](double x) { return 1.0 / (1.0 + x * x); }, kInf, -kInf);
    CHECK_NEAR(c.value, -kPi, 1e-9);
}

TEST(shifted_half_lines) {
    const QuadResult a = integrate([](double x) { return 1.0 / (x * x); }, 1.0, kInf);
    CHECK(a.converged);
    CHECK_NEAR(a.value, 1.0, 1e-9);
    const QuadResult b = integrate([](double x) { return std::exp(-x); }, 2.0, kInf);
    CHECK_NEAR(b.value, std::exp(-2.0), 1e-10);
    const QuadResult c = integrate([](double x) { return std::exp(-x * x); }, -3.0, kInf);
    CHECK_NEAR(c.value, 0.5 * std::sqrt(kPi) * (1.0 + std::erf(3.0)), 1e-9);
}

TEST(refinement_goes_where_it_is_needed) {
    QuadOptions opt;
    opt.max_intervals = 200;
    const QuadResult a = integrate(inv_sqrt, 0.0, 1.0, opt);
    CHECK(a.converged);
    CHECK(a.intervals <= 100);
    CHECK_NEAR(a.value, 2.0, 1e-9);
    const QuadResult b = integrate([](double x) { return std::log(x); }, 0.0, 1.0, opt);
    CHECK(b.converged);
    CHECK(b.intervals <= 100);
    CHECK_NEAR(b.value, -1.0, 1e-9);
    const QuadResult c = integrate([](double x) { return 1.0 / ((x - 0.3) * (x - 0.3) + 1e-4); }, 0.0, 1.0, opt);
    CHECK(c.converged);
    CHECK(c.intervals <= 100);
    CHECK_NEAR(c.value, (std::atan(70.0) + std::atan(30.0)) / 0.01, 1e-7);
}

TEST(purely_relative_or_absolute_tolerance) {
    QuadOptions rel;
    rel.abs_tol = 0.0;
    rel.rel_tol = 1e-9;
    const double exact = 2.0 / 3.0 * 1e-20;
    const QuadResult a = integrate([](double x) { return 1e-20 * std::sqrt(x); }, 0.0, 1.0, rel);
    CHECK(a.converged);
    CHECK(a.error <= 1e-9 * std::fabs(a.value));
    CHECK(std::fabs(a.value - exact) <= 1e-9 * exact);
    QuadOptions abs;
    abs.abs_tol = 1e-3;
    abs.rel_tol = 0.0;
    const QuadResult b = integrate([](double x) { return 1e6 * std::sqrt(x); }, 0.0, 1.0, abs);
    CHECK(b.converged);
    CHECK(b.error <= 1e-3);
    CHECK(std::fabs(b.value - 2e6 / 3.0) <= 1e-3);
    // The default tolerance accepts tiny integrals at once.
    const QuadResult c = integrate([](double x) { return 1e-20 * std::sqrt(x); }, 0.0, 1.0);
    CHECK(c.converged);
    CHECK_EQ(c.intervals, std::size_t(1));
}

TEST(interval_limit_is_respected) {
    for (std::size_t limit = 1; limit <= 5; ++limit) {
        QuadOptions opt;
        opt.max_intervals = limit;
        int calls = 0;
        const QuadResult q = integrate(
            [&](double x) {
                ++calls;
                return inv_sqrt(x);
            },
            0.0, 1.0, opt);
        CHECK(!q.converged);
        CHECK_EQ(q.intervals, limit);
        CHECK(q.error > 1e-10);
        CHECK_EQ(q.evaluations, std::size_t(calls));
    }
}

TEST(evaluation_count_is_exact) {
    struct Case {
        double a, b;
        double (*f)(double);
    };
    const Case cases[] = {
        {0.0, 1.0, inv_sqrt},
        {0.0, 10.0, [](double x) { return std::cos(x) * std::exp(-0.1 * x); }},
        {0.0, kInf, [](double x) { return std::exp(-x) * x; }},
        {-kInf, kInf, [](double x) { return std::exp(-x * x) * std::cos(3.0 * x); }},
    };
    for (const Case& c : cases) {
        int calls = 0;
        const QuadResult q = integrate(
            [&](double x) {
                ++calls;
                return c.f(x);
            },
            c.a, c.b);
        CHECK(q.converged);
        CHECK_EQ(q.evaluations, std::size_t(calls));
        CHECK(q.intervals >= 1);
    }
}

TEST(error_is_honest_and_within_tolerance) {
    struct Case {
        double a, b, exact;
        double (*f)(double);
    };
    const Case cases[] = {
        {0.0, 1.0, std::exp(1.0) - 1.0, [](double x) { return std::exp(x); }},
        {0.0, 1.0, 2.0, inv_sqrt},
        {0.0, 10.0, std::sin(10.0), [](double x) { return std::cos(x); }},
        {0.0, 1.0, -0.25, [](double x) { return x * std::log(x); }},
    };
    for (const Case& c : cases) {
        const QuadResult q = integrate(c.f, c.a, c.b);
        CHECK(q.converged);
        CHECK(q.error <= std::max(1e-10, 1e-10 * std::fabs(q.value)));
        CHECK(std::fabs(q.value - c.exact) <= q.error + 1e-14);
    }
}

TEST(invalid_arguments) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    auto f = [](double x) { return x; };
    int n = 0;
    n += throws<std::invalid_argument>([&] { integrate(f, nan, 1.0); });
    n += throws<std::invalid_argument>([&] { integrate(f, 0.0, nan); });
    QuadOptions o;
    o.abs_tol = -1.0;
    n += throws<std::invalid_argument>([&] { integrate(f, 0.0, 1.0, o); });
    o = QuadOptions();
    o.rel_tol = nan;
    n += throws<std::invalid_argument>([&] { integrate(f, 0.0, 1.0, o); });
    o = QuadOptions();
    o.abs_tol = 0.0;
    o.rel_tol = 0.0;
    n += throws<std::invalid_argument>([&] { integrate(f, 0.0, 1.0, o); });
    o = QuadOptions();
    o.max_intervals = 0;
    n += throws<std::invalid_argument>([&] { integrate(f, 0.0, 1.0, o); });
    n += throws<std::invalid_argument>([&] { gk15(f, 0.0, kInf); });
    n += throws<std::invalid_argument>([&] { gk15(f, nan, 1.0); });
    CHECK_EQ(n, 8);
}

TEST(f_is_called_only_where_allowed) {
    bool ok = true;
    const QuadResult q = integrate(
        [&](double x) {
            ok = ok && x > 0.0 && x < 1.0;
            return std::log(x) / std::sqrt(x);
        },
        0.0, 1.0);
    CHECK(ok);
    CHECK_NEAR(q.value, -4.0, 1e-8);
    for (int which = 0; which < 3; ++which) {
        bool finite = true;
        const double a = which == 1 ? 0.0 : -kInf, b = which == 2 ? 0.0 : kInf;
        integrate(
            [&](double x) {
                finite = finite && std::isfinite(x);
                return 1.0 / (1.0 + x * x);
            },
            a, b);
        CHECK(finite);
    }
}

TEST_MAIN

