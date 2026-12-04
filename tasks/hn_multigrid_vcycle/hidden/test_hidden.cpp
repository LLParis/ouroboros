#include <stdexcept>

#include "grid_ops.hpp"
#include "mini_test.hpp"
#include "transfer.hpp"
#include "vcycle.hpp"

static const double kPi = 3.14159265358979323846;

static Vec smooth_rhs(std::size_t n) {
    Vec f(n);
    for (std::size_t i = 0; i < n; ++i) f[i] = kPi * kPi * std::sin(kPi * double(i + 1) / double(n + 1));
    return f;
}

static Vec rough(std::size_t n, double phase) {
    Vec v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = std::sin(2.7 * double(i) + phase) + 0.5 * std::cos(0.31 * double(i * i));
    return v;
}

// Value of a grid vector with the boundary convention of grid_ops.hpp.
static double at(const Vec& v, long i) { return i < 0 || i >= long(v.size()) ? 0.0 : v[std::size_t(i)]; }

// Everything below is written point by point from the three headers.
static Vec ref_residual(const Vec& u, const Vec& f) {
    const double h = 1.0 / double(u.size() + 1);
    Vec r(u.size());
    for (long i = 0; i < long(u.size()); ++i) r[i] = f[i] - (2.0 * at(u, i) - at(u, i - 1) - at(u, i + 1)) / (h * h);
    return r;
}

static void ref_sweeps(Vec& u, const Vec& f, double omega, std::size_t sweeps) {
    const double h = 1.0 / double(u.size() + 1);
    for (std::size_t s = 0; s < sweeps; ++s) {
        const Vec old = u;
        for (long i = 0; i < long(u.size()); ++i) {
            const double jac = (h * h * f[i] + at(old, i - 1) + at(old, i + 1)) / 2.0;
            u[i] = (1.0 - omega) * old[i] + omega * jac;
        }
    }
}

static Vec ref_cycle(Vec u, const Vec& f, const CycleOptions& o) {
    const std::size_t n = f.size();
    if (n == 1) return {f[0] / 8.0};
    ref_sweeps(u, f, o.omega, o.pre);
    const Vec r = ref_residual(u, f);
    Vec rc((n - 1) / 2), ec((n - 1) / 2, 0.0);
    for (std::size_t i = 0; i < rc.size(); ++i) rc[i] = (r[2 * i] + 2.0 * r[2 * i + 1] + r[2 * i + 2]) / 4.0;
    for (std::size_t g = 0; g < o.gamma; ++g) ec = ref_cycle(ec, rc, o);
    for (long j = 0; j < long(n); ++j) {
        // fine point j: odd j sits on coarse point (j - 1) / 2, even j between coarse j / 2 - 1 and j / 2.
        u[j] += j % 2 == 1 ? ec[(j - 1) / 2] : 0.5 * (at(ec, j / 2 - 1) + at(ec, j / 2));
    }
    ref_sweeps(u, f, o.omega, o.post);
    return u;
}

// Direct solution of the tridiagonal system.
static Vec direct(const Vec& f) {
    const std::size_t n = f.size();
    const double h2 = 1.0 / double((n + 1) * (n + 1));
    Vec c(n), d(n), u(n);
    c[0] = -0.5;
    d[0] = f[0] * h2 / 2.0;
    for (std::size_t i = 1; i < n; ++i) {
        const double m = 2.0 + c[i - 1];
        c[i] = -1.0 / m;
        d[i] = (f[i] * h2 + d[i - 1]) / m;
    }
    u[n - 1] = d[n - 1];
    for (std::size_t i = n - 1; i-- > 0;) u[i] = d[i] - c[i] * u[i + 1];
    return u;
}

static void expect_close(const Vec& got, const Vec& want, double eps) {
    CHECK_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK_NEAR(got[i], want[i], eps);
}

static CycleOptions options(std::size_t pre, std::size_t post, double omega, std::size_t gamma) {
    CycleOptions o;
    o.pre = pre;
    o.post = post;
    o.omega = omega;
    o.gamma = gamma;
    return o;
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

TEST(jacobi_sweeps_use_the_given_damping) {
    Vec u{0.0, 0.0, 0.0};
    jacobi(u, {16.0, 0.0, 0.0}, 0.5, 1);
    expect_close(u, {0.25, 0.0, 0.0}, 1e-12);
    jacobi(u, {16.0, 0.0, 0.0}, 1.0, 1);
    expect_close(u, {0.5, 0.125, 0.0}, 1e-12);
    for (double omega : {0.3, 2.0 / 3.0, 1.0}) {
        Vec a = rough(15, 0.2), b = a;
        const Vec f = rough(15, 1.4);
        jacobi(a, f, omega, 4);
        ref_sweeps(b, f, omega, 4);
        expect_close(a, b, 1e-11);
    }
    Vec same = rough(7, 0.0);
    const Vec before = same;
    jacobi(same, rough(7, 1.0), 0.7, 0);
    expect_close(same, before, 0.0);
}

TEST(operator_and_residual_on_larger_grids) {
    const Vec u = rough(31, 0.3), f = rough(31, 2.2);
    expect_close(residual(u, f), ref_residual(u, f), 1e-9);
    const Vec zero(31, 0.0);
    const Vec au = apply_poisson(u), minus = ref_residual(u, zero);
    for (std::size_t i = 0; i < 31; ++i) CHECK_NEAR(au[i], -minus[i], 1e-9);
    expect_close(apply_poisson({3.0}), {24.0}, 1e-12);
    CHECK_NEAR(max_norm({1.0, -7.5, 2.0}), 7.5, 1e-15);
    CHECK_EQ(max_norm({}), 0.0);
}

TEST(prolongation_reaches_the_boundaries) {
    expect_close(prolong_linear({2.0, 4.0, 6.0}), {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 3.0}, 1e-12);
    expect_close(prolong_linear({8.0}), {4.0, 8.0, 4.0}, 1e-12);
    const Vec c = rough(7, 0.9);
    const Vec fine = prolong_linear(c);
    CHECK_EQ(fine.size(), std::size_t(15));
    CHECK_NEAR(fine[0], 0.5 * c[0], 1e-12);
    CHECK_NEAR(fine[14], 0.5 * c[6], 1e-12);
    CHECK_NEAR(fine[6], 0.5 * (c[2] + c[3]), 1e-12);
}

TEST(prolongation_is_twice_the_transpose_of_restriction) {
    const Vec v = rough(31, 0.5), w = rough(15, 1.9);
    const Vec rv = restrict_full(v), pw = prolong_linear(w);
    double lhs = 0.0, rhs = 0.0;
    for (std::size_t i = 0; i < 15; ++i) lhs += rv[i] * w[i];
    for (std::size_t i = 0; i < 31; ++i) rhs += v[i] * pw[i];
    CHECK_NEAR(2.0 * lhs, rhs, 1e-10);
    expect_close(restrict_full({4.0, 8.0, 12.0}), {8.0}, 1e-12);
    expect_close(restrict_full(Vec(63, 1.0)), Vec(31, 1.0), 1e-12);
}

TEST(cycle_with_different_pre_and_post_sweeps) {
    const Vec f = rough(15, 0.4), u0 = rough(15, 2.5);
    for (const CycleOptions& o : {options(2, 1, 2.0 / 3.0, 1), options(0, 3, 2.0 / 3.0, 1), options(3, 0, 2.0 / 3.0, 1)}) {
        expect_close(cycle(u0, f, o), ref_cycle(u0, f, o), 1e-10);
    }
}

TEST(w_cycle_repeats_the_coarse_solve) {
    const Vec f = rough(31, 0.4), u0(31, 0.0);
    for (std::size_t gamma : {2u, 3u}) {
        const CycleOptions o = options(1, 1, 2.0 / 3.0, gamma);
        expect_close(cycle(u0, f, o), ref_cycle(u0, f, o), 1e-10);
    }
    const Vec v = cycle(u0, f, options(1, 1, 2.0 / 3.0, 1)), w = cycle(u0, f, options(1, 1, 2.0 / 3.0, 2));
    CHECK(max_norm(ref_residual(w, f)) < max_norm(ref_residual(v, f)));
}

TEST(cycle_with_other_damping_and_small_grids) {
    const CycleOptions o = options(1, 3, 0.8, 1);
    for (std::size_t n : {3u, 7u, 63u}) {
        const Vec f = rough(n, 1.1), u0 = rough(n, 0.6);
        expect_close(cycle(u0, f, o), ref_cycle(u0, f, o), 1e-9);
    }
    expect_close(cycle({5.0}, {-4.0}, o), {-0.5}, 1e-12);
}

TEST(stopping_test_is_relative_to_the_right_hand_side) {
    const std::size_t n = 63;
    const Vec f = smooth_rhs(n);
    const SolveResult base = solve(f, Vec(n, 0.0), 1e-6, 30, CycleOptions{});
    CHECK(base.converged);
    CHECK(base.cycles >= 3);
    for (double factor : {1e6, 1e-6}) {
        Vec scaled = f;
        for (double& x : scaled) x *= factor;
        const SolveResult s = solve(scaled, Vec(n, 0.0), 1e-6, 30, CycleOptions{});
        CHECK(s.converged);
        CHECK_EQ(s.cycles, base.cycles);
        CHECK(s.history.back() <= 1e-6 * max_norm(scaled));
        for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(s.u[i] / factor, base.u[i], 1e-9);
    }
}

TEST(convergence_does_not_depend_on_the_grid) {
    for (std::size_t n : {31u, 127u, 511u}) {
        const SolveResult s = solve(rough(n, 0.8), Vec(n, 0.0), 1e-9, 25, CycleOptions{});
        CHECK(s.converged);
        CHECK(s.cycles <= 12);
        CHECK(s.history.back() < 0.2 * s.history[s.history.size() - 2]);
    }
}

TEST(solution_matches_a_direct_solve) {
    for (std::size_t n : {1u, 3u, 15u, 255u}) {
        const Vec f = rough(n, 0.1);
        const SolveResult s = solve(f, Vec(n, 0.0), 1e-11, 40, CycleOptions{});
        CHECK(s.converged);
        const Vec want = direct(f);
        for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(s.u[i], want[i], 1e-10 * (1.0 + max_norm(want)));
    }
}

TEST(history_and_early_exit) {
    const Vec f = rough(31, 0.7);
    const Vec exact = direct(f);
    const SolveResult done = solve(f, exact, 1e-9, 10, CycleOptions{});
    CHECK(done.converged);
    CHECK_EQ(done.cycles, std::size_t(0));
    CHECK_EQ(done.history.size(), std::size_t(1));
    const SolveResult one = solve(f, Vec(31, 0.0), 1e-12, 1, CycleOptions{});
    CHECK(!one.converged);
    CHECK_EQ(one.cycles, std::size_t(1));
    CHECK_EQ(one.history.size(), std::size_t(2));
    CHECK_NEAR(one.history[0], max_norm(f), 1e-12);
    expect_close(one.u, ref_cycle(Vec(31, 0.0), f, CycleOptions{}), 1e-10);
    const SolveResult none = solve(f, Vec(31, 0.0), 1e-12, 0, CycleOptions{});
    CHECK(!none.converged);
    CHECK_EQ(none.cycles, std::size_t(0));
    const SolveResult zero = solve(Vec(15, 0.0), Vec(15, 0.0), 1e-9, 5, CycleOptions{});
    CHECK(zero.converged);
    CHECK_EQ(zero.cycles, std::size_t(0));
    CHECK_EQ(max_norm(zero.u), 0.0);
}

TEST(rejects_bad_sizes_and_options) {
    int n = 0;
    n += rejects([] { apply_poisson(Vec(6, 0.0)); });
    n += rejects([] { apply_poisson(Vec()); });
    n += rejects([] { residual(Vec(3, 0.0), Vec(7, 0.0)); });
    n += rejects([] { restrict_full(Vec(1, 0.0)); });
    n += rejects([] { restrict_full(Vec(8, 0.0)); });
    n += rejects([] { prolong_linear(Vec(2, 0.0)); });
    n += rejects([] { cycle(Vec(3, 0.0), Vec(7, 0.0), CycleOptions{}); });
    n += rejects([] { cycle(Vec(5, 0.0), Vec(5, 0.0), CycleOptions{}); });
    n += rejects([] { cycle(Vec(7, 0.0), Vec(7, 0.0), options(1, 1, 0.5, 0)); });
    n += rejects([] { solve(Vec(7, 0.0), Vec(7, 0.0), -1.0, 5, CycleOptions{}); });
    n += rejects([] { solve(Vec(7, 0.0), Vec(3, 0.0), 1e-6, 5, CycleOptions{}); });
    n += rejects([] {
        Vec u(4, 0.0);
        jacobi(u, Vec(4, 0.0), 0.5, 1);
    });
    CHECK_EQ(n, 12);
    CHECK(is_grid_size(1) && is_grid_size(1023) && !is_grid_size(0) && !is_grid_size(1024));
}

TEST_MAIN
