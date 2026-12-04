#include <cmath>
#include <limits>
#include <stdexcept>

#include "dual.hpp"
#include "jacobian.hpp"
#include "mini_test.hpp"
#include "newton.hpp"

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

// Central differences of a scalar Dual function of several variables.
template <class Fn>
static std::vector<double> numeric_grad(Fn fn, std::vector<double> at) {
    std::vector<double> g(at.size());
    for (std::size_t j = 0; j < at.size(); ++j) {
        const double keep = at[j];
        std::vector<Dual> in;
        at[j] = keep + 1e-6;
        for (double v : at) in.push_back(Dual(v));
        const double up = fn(in).val;
        at[j] = keep - 1e-6;
        in.clear();
        for (double v : at) in.push_back(Dual(v));
        const double down = fn(in).val;
        at[j] = keep;
        g[j] = (up - down) / 2e-6;
    }
    return g;
}

template <class Fn>
static void check_gradient(Fn fn, const std::vector<double>& at, double eps) {
    std::vector<Dual> in;
    for (std::size_t j = 0; j < at.size(); ++j) in.push_back(variable(at[j], j, at.size()));
    const Dual out = fn(in);
    const std::vector<double> want = numeric_grad(fn, at);
    CHECK_EQ(out.grad.size(), at.size());
    for (std::size_t j = 0; j < at.size(); ++j) CHECK_NEAR(out.grad[j], want[j], eps);
}

TEST(zero_gradient_entries_contribute_exactly_zero) {
    const double inf = std::numeric_limits<double>::infinity();
    const Dual y = variable(0.0, 1, 2);
    const Dual r = sqrt(y);
    CHECK_EQ(r.val, 0.0);
    CHECK_EQ(r.grad.size(), std::size_t(2));
    CHECK_EQ(r.grad[0], 0.0);
    CHECK_EQ(r.grad[1], inf);
    const Dual l = log(y);
    CHECK_EQ(l.grad[0], 0.0);
    CHECK_EQ(l.grad[1], inf);
    const Dual x = variable(2.0, 0, 2);
    const Dual q = x / y;  // 2 / 0
    CHECK_EQ(q.grad[0], inf);
    CHECK_EQ(q.grad[1], -inf);
    const Dual p = pow(y, 0.5);
    CHECK_EQ(p.grad[0], 0.0);
    CHECK_EQ(p.grad[1], inf);
    // The first variable still passes through untouched afterwards.
    const Dual s = x * 3.0 + sqrt(y);
    CHECK_EQ(s.grad[0], 3.0);
    CHECK_EQ(s.grad[1], inf);
}

TEST(power_at_zero_and_negative_bases) {
    const Dual zero = variable(0.0, 0, 1);
    CHECK_EQ(pow(zero, 2.0).val, 0.0);
    CHECK_EQ(pow(zero, 2.0).grad[0], 0.0);
    CHECK_EQ(pow(zero, 1.0).grad[0], 1.0);
    CHECK_EQ(pow(zero, 3.5).grad[0], 0.0);
    const Dual neg = variable(-2.0, 0, 1);
    CHECK_NEAR(pow(neg, 3.0).val, -8.0, 1e-12);
    CHECK_NEAR(pow(neg, 3.0).grad[0], 12.0, 1e-12);
    CHECK_NEAR(pow(neg, 2.0).grad[0], -4.0, 1e-12);
    CHECK_NEAR(pow(neg, -1.0).grad[0], -0.25, 1e-12);
    // A Newton step on x^2 that lands exactly on 0 must stay well defined.
    const DualFn F = [](const std::vector<Dual>& v) { return std::vector<Dual>{pow(v[0], 2.0) + v[0]}; };
    const Jacobian jac = jacobian(F, {0.0});
    CHECK_EQ(jac.at(0, 0), 1.0);
}

TEST(hypot_is_scaled) {
    const Dual a = variable(3e200, 0, 2), b = variable(-4e200, 1, 2);
    const Dual h = hypot(a, b);
    CHECK_NEAR(h.val / 5e200, 1.0, 1e-12);
    CHECK_NEAR(h.grad[0], 0.6, 1e-12);
    CHECK_NEAR(h.grad[1], -0.8, 1e-12);
    const Dual t = hypot(variable(3e-200, 0, 2), variable(4e-200, 1, 2));
    CHECK_NEAR(t.val / 5e-200, 1.0, 1e-12);
    CHECK_NEAR(t.grad[0], 0.6, 1e-12);
    CHECK_NEAR(t.grad[1], 0.8, 1e-12);
    const Dual z = hypot(variable(0.0, 0, 2), variable(0.0, 1, 2));
    CHECK_EQ(z.val, 0.0);
    CHECK_EQ(z.grad.size(), std::size_t(2));
    CHECK_EQ(z.grad[0], 0.0);
    CHECK_EQ(z.grad[1], 0.0);
    const Dual one = hypot(variable(0.0, 0, 2), Dual(-2.0));
    CHECK_NEAR(one.val, 2.0, 1e-12);
    CHECK_EQ(one.grad[0], 0.0);
    CHECK_EQ(one.grad[1], 0.0);
    check_gradient([](const std::vector<Dual>& v) { return hypot(v[0] * v[1], v[1] - v[0]); }, {0.7, -1.3}, 1e-8);
}

TEST(atan2_gradient) {
    const Dual y = variable(1.0, 0, 2), x = variable(1.0, 1, 2);
    const Dual a = atan2(y, x);
    CHECK_NEAR(a.val, std::atan(1.0), 1e-12);
    CHECK_NEAR(a.grad[0], 0.5, 1e-12);
    CHECK_NEAR(a.grad[1], -0.5, 1e-12);
    const Dual left = atan2(variable(0.0, 0, 2), variable(-2.0, 1, 2));
    CHECK_NEAR(left.val, std::acos(-1.0), 1e-12);
    CHECK_NEAR(left.grad[0], -0.5, 1e-12);
    CHECK_NEAR(left.grad[1], 0.0, 1e-12);
    const Dual up = atan2(variable(4.0, 0, 2), variable(0.0, 1, 2));
    CHECK_NEAR(up.grad[0], 0.0, 1e-12);
    CHECK_NEAR(up.grad[1], -0.25, 1e-12);
    for (std::vector<double> at : {std::vector<double>{0.3, 0.9}, {-1.2, 0.4}, {-0.5, -0.8}, {2.0, -1.5}}) {
        check_gradient([](const std::vector<Dual>& v) { return atan2(v[0], v[1]); }, at, 1e-8);
    }
    CHECK_EQ(throws<std::domain_error>([] { atan2(variable(0.0, 0, 2), variable(0.0, 1, 2)); }), 1);
}

TEST(constants_mix_with_variables) {
    const Dual x = variable(2.0, 0, 3);
    const Dual c(5.0);
    CHECK(c.grad.empty());
    CHECK((c * c + 1.0).grad.empty());
    CHECK(sqrt(c).grad.empty());
    const Dual r = c - x * c;
    CHECK_NEAR(r.val, -5.0, 1e-12);
    CHECK_EQ(r.grad.size(), std::size_t(3));
    CHECK_NEAR(r.grad[0], -5.0, 1e-12);
    CHECK_EQ(r.grad[1], 0.0);
    const Dual q = 6.0 / x;
    CHECK_NEAR(q.grad[0], -1.5, 1e-12);
    const Dual m = -x;
    CHECK_NEAR(m.grad[0], -1.0, 1e-12);
    int n = 0;
    n += throws<std::invalid_argument>([&] { x + variable(1.0, 0, 2); });
    n += throws<std::invalid_argument>([&] { x * variable(1.0, 1, 4); });
    n += throws<std::invalid_argument>([&] { hypot(x, variable(1.0, 1, 4)); });
    n += throws<std::invalid_argument>([] { variable(1.0, 2, 2); });
    CHECK_EQ(n, 4);
}

TEST(composite_gradients_match_finite_differences) {
    check_gradient(
        [](const std::vector<Dual>& v) { return exp(v[0] * v[1]) / (v[2] * v[2] + 1.0) - sin(v[1] - v[2]) * log(v[0]); },
        {1.3, -0.4, 0.7}, 1e-8);
    check_gradient([](const std::vector<Dual>& v) { return sqrt(v[0] / v[1]) * cos(v[0]) + pow(v[1], 2.5) / v[0]; },
                   {0.8, 1.9}, 1e-8);
    check_gradient([](const std::vector<Dual>& v) { return v[0] / (v[0] + v[1]) - 3.0 / v[1] + pow(v[0] - 2.0, 3.0); },
                   {0.6, 1.1}, 1e-8);
}

TEST(jacobian_with_constant_outputs) {
    const DualFn f = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{Dual(7.0), v[0] * v[2], Dual(1.0) + 2.0, v[1] - v[1], v[1] / v[0]};
    };
    const Jacobian jac = jacobian(f, {2.0, 3.0, 4.0});
    CHECK_EQ(jac.m, std::size_t(5));
    CHECK_EQ(jac.n, std::size_t(3));
    CHECK_EQ(jac.J.size(), std::size_t(15));
    const double want[15] = {0, 0, 0, 4, 0, 2, 0, 0, 0, 0, 0, 0, -0.75, 0.5, 0};
    for (std::size_t e = 0; e < 15; ++e) CHECK_NEAR(jac.J[e], want[e], 1e-12);
    CHECK_NEAR(jac.f[0], 7.0, 0.0);
    CHECK_NEAR(jac.f[2], 3.0, 0.0);
    CHECK_NEAR(jac.f[4], 1.5, 1e-12);
    int n = 0;
    n += throws<std::invalid_argument>([&] { jacobian(f, {}); });
    n += throws<std::invalid_argument>([] { jacobian([](const std::vector<Dual>&) { return std::vector<Dual>{}; }, {1.0}); });
    n += throws<std::invalid_argument>(
        [] { jacobian([](const std::vector<Dual>&) { return std::vector<Dual>{variable(1.0, 0, 3)}; }, {1.0, 2.0}); });
    CHECK_EQ(n, 3);
}

TEST(solve_linear_exchanges_rows_when_needed) {
    std::vector<double> x;
    CHECK(solve_linear({0.0, 1.0, 1.0, 0.0}, {3.0, 4.0}, 2, x));
    CHECK_NEAR(x[0], 4.0, 1e-12);
    CHECK_NEAR(x[1], 3.0, 1e-12);
    CHECK(solve_linear({0.0, 2.0, 1.0, 1.0, 0.0, 3.0, 4.0, 1.0, 0.0}, {7.0, 10.0, 6.0}, 3, x));
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 2.0, 1e-12);
    CHECK_NEAR(x[2], 3.0, 1e-12);
    // A tiny leading entry must not destroy the accuracy.
    CHECK(solve_linear({1e-20, 1.0, 1.0, 1.0}, {1.0, 2.0}, 2, x));
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 1.0, 1e-12);
}

TEST(solve_linear_reports_singular_matrices) {
    std::vector<double> x{42.0};
    CHECK(!solve_linear({1.0, 2.0, 2.0, 4.0}, {1.0, 1.0}, 2, x));
    CHECK(!solve_linear({1.0, 2.0, 3.0, 0.0, 0.0, 0.0, 4.0, 5.0, 6.0}, {1.0, 1.0, 1.0}, 3, x));
    CHECK(!solve_linear({1.0, 0.0, 3.0, 2.0, 0.0, 1.0, 4.0, 0.0, 6.0}, {1.0, 1.0, 1.0}, 3, x));
    CHECK(!solve_linear({3.0, 5.0, 7.0, 1.0, 1.0, 2.0, 12.0, 20.0, 28.0}, {1.0, 1.0, 1.0}, 3, x));
    CHECK(!solve_linear({0.0}, {1.0}, 1, x));
    CHECK_EQ(x.size(), std::size_t(1));
    CHECK_EQ(x[0], 42.0);
    int n = 0;
    n += throws<std::invalid_argument>([&] { solve_linear({}, {}, 0, x); });
    n += throws<std::invalid_argument>([&] { solve_linear({1.0, 2.0, 3.0}, {1.0, 1.0}, 2, x); });
    n += throws<std::invalid_argument>([&] { solve_linear({1.0, 2.0, 3.0, 4.0}, {1.0}, 2, x); });
    CHECK_EQ(n, 3);
}

TEST(newton_on_a_system_with_zero_diagonal) {
    // F = (y - 1, x - 2): linear, solved by one full step.
    const DualFn F = [](const std::vector<Dual>& v) { return std::vector<Dual>{v[1] - 1.0, v[0] - 2.0}; };
    const NewtonResult r = newton_solve(F, {10.0, -7.0}, NewtonOptions{});
    CHECK(r.status == NewtonStatus::Converged);
    CHECK_EQ(r.iterations, std::size_t(1));
    CHECK_EQ(r.halvings, std::size_t(0));
    CHECK_NEAR(r.x[0], 2.0, 1e-12);
    CHECK_NEAR(r.x[1], 1.0, 1e-12);
    // Rosenbrock's stationarity system written with a power.
    const DualFn G = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{(v[0] - 1.0) * 2.0 - (v[1] - pow(v[0], 2.0)) * v[0] * 40.0, (v[1] - pow(v[0], 2.0)) * 20.0};
    };
    const NewtonResult s = newton_solve(G, {0.0, 0.0}, NewtonOptions{});
    CHECK(s.status == NewtonStatus::Converged);
    CHECK_NEAR(s.x[0], 1.0, 1e-8);
    CHECK_NEAR(s.x[1], 1.0, 1e-8);
}

TEST(newton_line_search_follows_the_contract) {
    // Undamped Newton diverges for atan from 3; the full step and the half
    // step both increase |F|, the quarter step is the first that qualifies.
    const DualFn F = [](const std::vector<Dual>& v) { return std::vector<Dual>{atan2(v[0], Dual(1.0))}; };
    const NewtonResult r = newton_solve(F, {3.0}, NewtonOptions{});
    CHECK(r.status == NewtonStatus::Converged);
    CHECK_NEAR(r.x[0], 0.0, 1e-10);
    CHECK_EQ(r.halvings, std::size_t(2));
    CHECK_EQ(r.iterations, std::size_t(4));
    NewtonOptions two;
    two.max_halvings = 2;
    const NewtonResult s = newton_solve(F, {3.0}, two);
    CHECK(s.status == NewtonStatus::Converged);
    CHECK_EQ(s.halvings, std::size_t(2));
    CHECK_EQ(s.iterations, std::size_t(4));
    NewtonOptions one;
    one.max_halvings = 1;
    const NewtonResult f = newton_solve(F, {3.0}, one);
    CHECK(f.status == NewtonStatus::LineSearchFailed);
    CHECK_EQ(f.iterations, std::size_t(0));
    CHECK_EQ(f.halvings, std::size_t(1));
    CHECK_EQ(f.x[0], 3.0);
    CHECK_NEAR(f.residual, std::atan(3.0), 1e-12);
    NewtonOptions none;
    none.max_halvings = 0;
    const NewtonResult g = newton_solve(F, {3.0}, none);
    CHECK(g.status == NewtonStatus::LineSearchFailed);
    CHECK_EQ(g.halvings, std::size_t(0));
    // One accepted step, then the limit.
    NewtonOptions step;
    step.max_iter = 1;
    const NewtonResult h = newton_solve(F, {3.0}, step);
    CHECK(h.status == NewtonStatus::MaxIterations);
    CHECK_EQ(h.iterations, std::size_t(1));
    CHECK_EQ(h.halvings, std::size_t(2));
    CHECK_NEAR(h.x[0], 3.0 - 0.25 * std::atan(3.0) * 10.0, 1e-12);
}

TEST(newton_convergence_uses_the_largest_component) {
    const DualFn F = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{v[0] - 1.0, v[1] - 2.0, v[2] - 3.0, v[3] - 4.0};
    };
    NewtonOptions options;
    options.tol = 0.5;
    // Every component is 0.4: the largest is below tol although the
    // Euclidean norm (0.8) is not.
    const NewtonResult r = newton_solve(F, {1.4, 2.4, 2.6, 3.6}, options);
    CHECK(r.status == NewtonStatus::Converged);
    CHECK_EQ(r.iterations, std::size_t(0));
    CHECK_NEAR(r.residual, 0.4, 1e-12);
    CHECK_NEAR(r.x[0], 1.4, 0.0);
    const NewtonResult s = newton_solve(F, {1.75, 2.0, 3.0, 4.0}, options);
    CHECK(s.status == NewtonStatus::Converged);
    CHECK_EQ(s.iterations, std::size_t(1));
    CHECK_NEAR(s.x[0], 1.0, 1e-12);
    // residual == tol exactly counts as converged.
    const NewtonResult e = newton_solve(F, {1.5, 2.0, 3.0, 4.0}, options);
    CHECK_EQ(e.iterations, std::size_t(0));
}

TEST(newton_reports_singular_jacobians_and_bad_input) {
    const DualFn F = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{v[0] + v[1] * 2.0 - 1.0, v[0] * 2.0 + v[1] * 4.0 + 3.0};
    };
    const NewtonResult r = newton_solve(F, {0.5, 0.25}, NewtonOptions{});
    CHECK(r.status == NewtonStatus::Singular);
    CHECK_EQ(r.iterations, std::size_t(0));
    CHECK_EQ(r.x[0], 0.5);
    CHECK_EQ(r.x[1], 0.25);
    CHECK_NEAR(r.residual, 5.0, 1e-12);
    // A constant equation has a zero row.
    const DualFn G = [](const std::vector<Dual>& v) { return std::vector<Dual>{v[0] - 1.0, Dual(2.0)}; };
    CHECK(newton_solve(G, {0.0, 0.0}, NewtonOptions{}).status == NewtonStatus::Singular);
    int n = 0;
    n += throws<std::invalid_argument>([&] { newton_solve(F, {}, NewtonOptions{}); });
    n += throws<std::invalid_argument>([&] { newton_solve(F, {1.0, 2.0, 3.0}, NewtonOptions{}); });
    n += throws<std::invalid_argument>([&] {
        newton_solve([](const std::vector<Dual>& v) { return std::vector<Dual>{v[0], v[0], v[0]}; }, {1.0, 2.0}, NewtonOptions{});
    });
    CHECK_EQ(n, 3);
}

TEST_MAIN

