#include "cg.hpp"
#include "mini_test.hpp"
#include "tridiag.hpp"

static double residual(const Tridiag& t, const std::vector<double>& x, const std::vector<double>& b) {
    std::vector<double> y = multiply(t, x);
    double sum = 0.0;
    for (std::size_t i = 0; i < b.size(); ++i) sum += (y[i] - b[i]) * (y[i] - b[i]);
    return std::sqrt(sum);
}

static Tridiag varying(std::size_t n) {
    Tridiag t{std::vector<double>(n, 0.0), std::vector<double>(n, 0.0), std::vector<double>(n, 0.0)};
    for (std::size_t i = 0; i + 1 < n; ++i) t.upper[i] = t.lower[i + 1] = -1.0 - double(i % 4);
    for (std::size_t i = 0; i < n; ++i) t.diag[i] = 1.0 - (i > 0 ? t.lower[i] : 0.0) - t.upper[i];
    return t;
}

static std::vector<double> rhs(std::size_t n) {
    std::vector<double> b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = 1.0 + double(i % 5);
    return b;
}

TEST(solve_constant_coefficients) {
    std::size_t n = 12;
    Tridiag t{std::vector<double>(n, -1.0), std::vector<double>(n, 4.0), std::vector<double>(n, -1.0)};
    std::vector<double> b = rhs(n);
    CHECK(residual(t, solve(t, b), b) < 1e-11);
}

TEST(solve_varying_coefficients) {
    Tridiag t = varying(12);
    std::vector<double> b = rhs(12);
    CHECK(residual(t, solve(t, b), b) < 1e-11);
}

TEST(plain_cg_converges) {
    Tridiag t = varying(30);
    std::vector<double> b = rhs(30), x(30, 0.0);
    Op A = [&](const std::vector<double>& v) { return multiply(t, v); };
    Op I = [](const std::vector<double>& v) { return v; };
    CgResult r = pcg(A, I, b, x, 1e-9, 200);
    CHECK(r.converged);
    CHECK(residual(t, x, b) < 1e-7);
}

TEST(jacobi_on_badly_scaled_system) {
    std::size_t n = 40;
    Tridiag t = varying(n);
    std::vector<double> scale(n);
    for (std::size_t i = 0; i < n; ++i) scale[i] = std::pow(10.0, double(i % 5) - 2.0);
    for (std::size_t i = 0; i < n; ++i) {
        t.diag[i] *= scale[i] * scale[i];
        if (i + 1 < n) t.upper[i] *= scale[i] * scale[i + 1];
        if (i > 0) t.lower[i] *= scale[i] * scale[i - 1];
    }
    std::vector<double> b = rhs(n), x(n, 0.0);
    Op A = [&](const std::vector<double>& v) { return multiply(t, v); };
    Op M = [&](const std::vector<double>& v) {
        std::vector<double> z(v.size());
        for (std::size_t i = 0; i < v.size(); ++i) z[i] = v[i] / t.diag[i];
        return z;
    };
    CgResult r = pcg(A, M, b, x, 1e-8, 80);
    CHECK(r.converged);
    CHECK(residual(t, x, b) < 1e-6);
}

TEST(exact_preconditioner_needs_one_direction) {
    Tridiag t = varying(25);
    std::vector<double> b = rhs(25), x(25, 0.0);
    Op A = [&](const std::vector<double>& v) { return multiply(t, v); };
    Op M = [&](const std::vector<double>& v) { return solve(t, v); };
    CgResult r = pcg(A, M, b, x, 1e-8, 5);
    CHECK(r.converged);
    CHECK_EQ(r.iterations, 1);
}

TEST_MAIN
