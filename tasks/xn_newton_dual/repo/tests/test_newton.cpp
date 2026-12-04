#include <cmath>
#include <stdexcept>

#include "dual.hpp"
#include "jacobian.hpp"
#include "mini_test.hpp"
#include "newton.hpp"

TEST(dual_sum_and_product) {
    const Dual x = variable(3.0, 0, 2), y = variable(2.0, 1, 2);
    const Dual p = x * y + x;
    CHECK_NEAR(p.val, 9.0, 1e-12);
    CHECK_NEAR(p.grad[0], 3.0, 1e-12);
    CHECK_NEAR(p.grad[1], 3.0, 1e-12);
    const Dual q = x - y * 4.0 + 1.0;
    CHECK_NEAR(q.val, -4.0, 1e-12);
    CHECK_NEAR(q.grad[0], 1.0, 1e-12);
    CHECK_NEAR(q.grad[1], -4.0, 1e-12);
}

TEST(dual_quotient) {
    const Dual x = variable(3.0, 0, 2), y = variable(2.0, 1, 2);
    const Dual q = x / y;
    CHECK_NEAR(q.val, 1.5, 1e-12);
    CHECK_NEAR(q.grad[0], 0.5, 1e-12);
    CHECK_NEAR(q.grad[1], -0.75, 1e-12);
}

TEST(dual_elementary_functions) {
    const Dual x = variable(0.5, 0, 1);
    CHECK_NEAR(exp(x).grad[0], std::exp(0.5), 1e-12);
    CHECK_NEAR(log(x).grad[0], 2.0, 1e-12);
    CHECK_NEAR(sin(x).grad[0], std::cos(0.5), 1e-12);
    CHECK_NEAR(cos(x).grad[0], -std::sin(0.5), 1e-12);
    CHECK_NEAR(sqrt(x).val, std::sqrt(0.5), 1e-12);
    CHECK_NEAR(sqrt(x).grad[0], 0.5 / std::sqrt(0.5), 1e-12);
    // Chain rule: d/dx exp(sin(x)) = cos(x) exp(sin(x)).
    CHECK_NEAR(exp(sin(x)).grad[0], std::cos(0.5) * std::exp(std::sin(0.5)), 1e-12);
}

TEST(dual_power) {
    const Dual x = variable(2.0, 0, 1);
    CHECK_NEAR(pow(x, 3.0).val, 8.0, 1e-12);
    CHECK_NEAR(pow(x, 3.0).grad[0], 12.0, 1e-12);
    CHECK_NEAR(pow(x, 0.5).grad[0], 0.25 * std::sqrt(2.0), 1e-12);
}

TEST(jacobian_of_a_map_with_three_outputs) {
    const DualFn f = [](const std::vector<Dual>& v) { return std::vector<Dual>{v[0] * v[1], v[0] + v[1], v[0]}; };
    const Jacobian jac = jacobian(f, {3.0, 5.0});
    CHECK_EQ(jac.m, std::size_t(3));
    CHECK_EQ(jac.n, std::size_t(2));
    CHECK_NEAR(jac.f[0], 15.0, 1e-12);
    CHECK_NEAR(jac.at(0, 0), 5.0, 1e-12);
    CHECK_NEAR(jac.at(0, 1), 3.0, 1e-12);
    CHECK_NEAR(jac.at(1, 0), 1.0, 1e-12);
    CHECK_NEAR(jac.at(1, 1), 1.0, 1e-12);
    CHECK_NEAR(jac.at(2, 0), 1.0, 1e-12);
    CHECK_NEAR(jac.at(2, 1), 0.0, 1e-12);
}

TEST(solve_linear_two_by_two) {
    std::vector<double> x;
    CHECK(solve_linear({2.0, 1.0, 1.0, 3.0}, {5.0, 10.0}, 2, x));
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 3.0, 1e-12);
}

TEST(newton_finds_the_root_of_a_cubic) {
    const DualFn F = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{v[0] * v[0] * v[0] - v[0] * 2.0 - 5.0};
    };
    const NewtonResult r = newton_solve(F, {2.0}, NewtonOptions{});
    CHECK(r.status == NewtonStatus::Converged);
    CHECK_NEAR(r.x[0], 2.0945514815423265, 1e-9);
    CHECK(r.residual <= 1e-10);
    CHECK(r.iterations >= 2 && r.iterations <= 8);
}

TEST(newton_solves_a_two_by_two_system) {
    // x^2 + y^2 = 4 and x / y = 1: the root in the first quadrant is (sqrt 2, sqrt 2).
    const DualFn F = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{v[0] * v[0] + v[1] * v[1] - 4.0, v[0] / v[1] - 1.0};
    };
    const NewtonResult r = newton_solve(F, {1.0, 2.0}, NewtonOptions{});
    CHECK(r.status == NewtonStatus::Converged);
    CHECK_NEAR(r.x[0], std::sqrt(2.0), 1e-8);
    CHECK_NEAR(r.x[1], std::sqrt(2.0), 1e-8);
}

TEST(newton_stops_at_the_iteration_limit) {
    const DualFn F = [](const std::vector<Dual>& v) {
        return std::vector<Dual>{v[0] * v[0] * v[0] - v[0] * 2.0 - 5.0};
    };
    NewtonOptions options;
    options.max_iter = 1;
    const NewtonResult r = newton_solve(F, {2.0}, options);
    CHECK(r.status == NewtonStatus::MaxIterations);
    CHECK_EQ(r.iterations, std::size_t(1));
    CHECK_NEAR(r.x[0], 2.1, 1e-12);
}

TEST_MAIN

