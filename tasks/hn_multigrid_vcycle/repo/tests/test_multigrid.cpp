#include "grid_ops.hpp"
#include "mini_test.hpp"
#include "transfer.hpp"
#include "vcycle.hpp"

static const double kPi = 3.14159265358979323846;

// f = pi^2 sin(pi x), whose exact solution is sin(pi x).
static Vec smooth_rhs(std::size_t n) {
    Vec f(n);
    for (std::size_t i = 0; i < n; ++i) f[i] = kPi * kPi * std::sin(kPi * double(i + 1) / double(n + 1));
    return f;
}

TEST(operator_values_on_three_points) {
    Vec au = apply_poisson({1.0, 2.0, 3.0});
    CHECK_NEAR(au[0], 0.0, 1e-12);
    CHECK_NEAR(au[1], 0.0, 1e-12);
    CHECK_NEAR(au[2], 64.0, 1e-12);
    CHECK(is_grid_size(7));
    CHECK(!is_grid_size(6));
}

TEST(residual_is_f_minus_au) {
    Vec r = residual({1.0, 2.0, 3.0}, {5.0, 5.0, 5.0});
    CHECK_NEAR(r[0], 5.0, 1e-12);
    CHECK_NEAR(r[1], 5.0, 1e-12);
    CHECK_NEAR(r[2], -59.0, 1e-12);
}

TEST(restriction_by_hand) {
    Vec c = restrict_full({1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0});
    CHECK_EQ(c.size(), std::size_t(3));
    CHECK_NEAR(c[0], 2.0, 1e-12);
    CHECK_NEAR(c[1], 4.0, 1e-12);
    CHECK_NEAR(c[2], 6.0, 1e-12);
}

TEST(prolongation_between_coarse_points) {
    Vec fine = prolong_linear({2.0, 4.0, 6.0});
    CHECK_EQ(fine.size(), std::size_t(7));
    CHECK_NEAR(fine[1], 2.0, 1e-12);
    CHECK_NEAR(fine[2], 3.0, 1e-12);
    CHECK_NEAR(fine[3], 4.0, 1e-12);
    CHECK_NEAR(fine[4], 5.0, 1e-12);
    CHECK_NEAR(fine[5], 6.0, 1e-12);
}

TEST(one_point_grid_is_solved_exactly) {
    Vec u = cycle({0.0}, {8.0}, CycleOptions{});
    CHECK_NEAR(u[0], 1.0, 1e-12);
    CHECK_NEAR(residual(u, {8.0})[0], 0.0, 1e-12);
}

TEST(jacobi_reduces_a_rough_error) {
    Vec u{1.0, -1.0, 1.0, -1.0, 1.0, -1.0, 1.0};
    const Vec zero(7, 0.0);
    jacobi(u, zero, 2.0 / 3.0, 3);
    CHECK(max_norm(u) < 0.2);
}

TEST(smooth_problem_is_solved) {
    const std::size_t n = 63;
    SolveResult s = solve(smooth_rhs(n), Vec(n, 0.0), 1e-8, 15, CycleOptions{});
    CHECK(s.converged);
    CHECK_EQ(s.history.size(), s.cycles + 1);
    for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(s.u[i], std::sin(kPi * double(i + 1) / double(n + 1)), 1e-3);
}

TEST(residual_history_is_recorded) {
    const std::size_t n = 63;
    const Vec f = smooth_rhs(n);
    SolveResult s = solve(f, Vec(n, 0.0), 1e-6, 15, CycleOptions{});
    CHECK(s.converged);
    CHECK(s.cycles >= 1);
    CHECK_NEAR(s.history.front(), max_norm(f), 1e-12);
    CHECK(s.history.back() <= 1e-6 * max_norm(f));
    CHECK_NEAR(s.history.back(), max_norm(residual(s.u, f)), 1e-12);
}

TEST_MAIN
