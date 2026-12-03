#include <random>
#include <stdexcept>

#include "cg.hpp"
#include "mini_test.hpp"
#include "tridiag.hpp"

using Vec = std::vector<double>;

static double norm(const Vec& v) {
    double sum = 0.0;
    for (double e : v) sum += e * e;
    return std::sqrt(sum);
}

static Vec random_vec(std::size_t n, double scale, unsigned seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-scale, scale);
    Vec v(n);
    for (double& e : v) e = value(gen);
    return v;
}

static Op dense_spd(std::size_t n, unsigned seed) {
    Vec b = random_vec(n * n, 1.0, seed);
    return [b, n](const Vec& v) {
        Vec w(n, 0.0), y(n, 0.0);
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j) w[i] += b[i * n + j] * v[j];
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j) y[j] += b[i * n + j] * w[i];
        for (std::size_t i = 0; i < n; ++i) y[i] += 2.0 * v[i];
        return y;
    };
}

static const Op identity = [](const Vec& v) { return v; };

static double true_residual(const Op& A, const Vec& x, const Vec& b) {
    Vec y = A(x);
    for (std::size_t i = 0; i < y.size(); ++i) y[i] -= b[i];
    return norm(y);
}

TEST(warm_start_reaches_the_solution) {
    Op A = dense_spd(30, 1);
    Vec b = random_vec(30, 1.0, 2), x = random_vec(30, 5.0, 3);
    CgResult r = pcg(A, identity, b, x, 1e-10, 300);
    CHECK(r.converged);
    CHECK(true_residual(A, x, b) <= 1e-8 * norm(b));
}

TEST(exact_guess_uses_no_directions) {
    Op A = dense_spd(12, 4);
    Vec solution = random_vec(12, 1.0, 5), b = A(solution), x = solution;
    CgResult r = pcg(A, identity, b, x, 1e-10, 50);
    CHECK(r.converged);
    CHECK_EQ(r.iterations, 0);
    CHECK(x == solution);
}

TEST(tiny_right_hand_side_is_still_solved) {
    Op A = dense_spd(20, 6);
    Vec solution = random_vec(20, 1e-13, 7), b = A(solution), x(20, 0.0);
    CgResult r = pcg(A, identity, b, x, 1e-9, 300);
    CHECK(r.converged);
    for (std::size_t i = 0; i < 20; ++i) CHECK(std::fabs(x[i] - solution[i]) <= 1e-19);
}

TEST(huge_right_hand_side_stops) {
    Op A = dense_spd(20, 8);
    Vec b = random_vec(20, 1e12, 9), x(20, 0.0);
    CgResult r = pcg(A, identity, b, x, 1e-8, 300);
    CHECK(r.converged);
    CHECK(true_residual(A, x, b) <= 1e-6 * norm(b));
}

TEST(zero_right_hand_side_gives_zero) {
    Op A = dense_spd(6, 10);
    Vec b(6, 0.0), x = random_vec(6, 1.0, 11);
    CgResult r = pcg(A, identity, b, x, 1e-8, 50);
    CHECK(r.converged);
    CHECK_EQ(r.iterations, 0);
    CHECK(x == Vec(6, 0.0));
}

TEST(line_preconditioner_beats_none) {
    const std::size_t nx = 24, ny = 7, n = nx * ny;
    Vec cx(nx);
    for (std::size_t i = 0; i < nx; ++i) cx[i] = 40.0 + 35.0 * std::sin(double(i));
    Tridiag line{Vec(nx, 0.0), Vec(nx, 0.0), Vec(nx, 0.0)};
    for (std::size_t i = 0; i < nx; ++i) {
        if (i + 1 < nx) line.upper[i] = -cx[i];
        if (i > 0) line.lower[i] = -cx[i - 1];
        line.diag[i] = (i > 0 ? cx[i - 1] : 0.0) + (i + 1 < nx ? cx[i] : 0.0) + 2.0 + 0.5;
    }
    Op A = [&](const Vec& v) {
        Vec y(n);
        for (std::size_t r = 0; r < ny; ++r) {
            Vec row(v.begin() + r * nx, v.begin() + (r + 1) * nx);
            row = multiply(line, row);
            for (std::size_t i = 0; i < nx; ++i) {
                y[r * nx + i] = row[i];
                if (r > 0) y[r * nx + i] -= v[(r - 1) * nx + i];
                if (r + 1 < ny) y[r * nx + i] -= v[(r + 1) * nx + i];
            }
        }
        return y;
    };
    Op M = [&](const Vec& v) {
        Vec y(n);
        for (std::size_t r = 0; r < ny; ++r) {
            Vec part = solve(line, Vec(v.begin() + r * nx, v.begin() + (r + 1) * nx));
            for (std::size_t i = 0; i < nx; ++i) y[r * nx + i] = part[i];
        }
        return y;
    };
    Vec b = random_vec(n, 1.0, 12), plain(n, 0.0), preconditioned(n, 0.0);
    CgResult p = pcg(A, identity, b, plain, 1e-8, 5000);
    CgResult q = pcg(A, M, b, preconditioned, 1e-8, 5000);
    CHECK(p.converged);
    CHECK(q.converged);
    CHECK(q.iterations * 2 < p.iterations);
    CHECK(true_residual(A, preconditioned, b) <= 1e-6 * norm(b));
}

TEST(tridiagonal_solve_any_size) {
    for (std::size_t n : {1u, 2u, 3u, 17u, 60u}) {
        Vec lo = random_vec(n, 1.0, unsigned(n)), up = random_vec(n, 1.0, unsigned(n + 100)), d(n);
        for (std::size_t i = 0; i < n; ++i) d[i] = 3.0 + std::fabs(lo[i]) + std::fabs(up[i]);
        Tridiag t{lo, d, up};
        Vec b = random_vec(n, 2.0, unsigned(n + 200));
        Vec y = multiply(t, solve(t, b));
        for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(y[i], b[i], 1e-11);
    }
}

TEST(reports_running_out_of_directions) {
    Op A = dense_spd(30, 13);
    Vec b = random_vec(30, 1.0, 14), x(30, 0.0);
    CgResult r = pcg(A, identity, b, x, 1e-14, 2);
    CHECK(!r.converged);
    CHECK_EQ(r.iterations, 2);
}

TEST(length_mismatch_throws) {
    Vec b(3, 1.0), x(4, 0.0);
    bool threw = false;
    try {
        pcg(identity, identity, b, x, 1e-8, 5);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
