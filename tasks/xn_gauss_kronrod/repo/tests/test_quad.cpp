#include <cmath>
#include <vector>

#include "gk15.hpp"
#include "mini_test.hpp"
#include "quad.hpp"

static const double kPi = std::acos(-1.0);
static const double kInf = INFINITY;

TEST(rule_degrees_of_exactness) {
    const RuleResult r = gk15([](double x) { return std::pow(x, 22); }, 0.0, 1.0);
    CHECK_NEAR(r.value, 1.0 / 23.0, 1e-15);
    const RuleResult p = gk15([](double x) { return std::pow(x, 13) - 2.0 * x * x; }, -1.0, 2.0);
    const double exact = (16384.0 - 1.0) / 14.0 - 2.0 * (8.0 + 1.0) / 3.0;
    CHECK_NEAR(p.value, exact, 1e-11);
    CHECK_NEAR(p.gauss, exact, 1e-11);
    CHECK(p.error <= 1e-11);
}

TEST(rule_samples_inside_the_interval) {
    int calls = 0;
    bool inside = true;
    gk15(
        [&](double x) {
            ++calls;
            inside = inside && x > 0.0 && x < 3.0;
            return x;
        },
        0.0, 3.0);
    CHECK_EQ(calls, 15);
    CHECK(inside);
}

TEST(rule_orientation) {
    const RuleResult r = gk15([](double x) { return std::exp(x); }, 2.0, 0.0);
    CHECK_NEAR(r.value, -(std::exp(2.0) - 1.0), 1e-13);
}

TEST(rule_on_an_empty_interval) {
    const RuleResult r = gk15([](double x) { return x * x + 1.0; }, 1.5, 1.5);
    CHECK_EQ(r.value, 0.0);
    CHECK_EQ(r.error, 0.0);
}

TEST(sine_over_half_a_period) {
    const QuadResult q = integrate([](double x) { return std::sin(x); }, 0.0, kPi);
    CHECK(q.converged);
    CHECK_NEAR(q.value, 2.0, 1e-10);
    CHECK(q.error <= 1e-10);
}

TEST(inverse_square_root_singularity) {
    const QuadResult q = integrate([](double x) { return 1.0 / std::sqrt(x); }, 0.0, 1.0);
    CHECK(q.converged);
    CHECK(q.intervals <= 100);
    CHECK_NEAR(q.value, 2.0, 1e-9);
}

TEST(exponential_on_the_half_line) {
    const QuadResult q = integrate([](double x) { return std::exp(-x); }, 0.0, kInf);
    CHECK(q.converged);
    CHECK_NEAR(q.value, 1.0, 1e-9);
}

TEST(error_estimate_covers_the_actual_error) {
    QuadOptions opt;
    opt.abs_tol = 1e-6;
    opt.rel_tol = 1e-6;
    const QuadResult q = integrate([](double x) { return std::exp(x); }, 0.0, 1.0, opt);
    CHECK(q.converged);
    CHECK(q.error <= 1e-6);
    CHECK(std::fabs(q.value - (std::exp(1.0) - 1.0)) <= q.error + 1e-15);
}

TEST(polynomial_value) {
    const QuadResult q = integrate([](double x) { return x * x; }, 0.0, 3.0);
    CHECK_NEAR(q.value, 9.0, 1e-12);
}

TEST_MAIN

