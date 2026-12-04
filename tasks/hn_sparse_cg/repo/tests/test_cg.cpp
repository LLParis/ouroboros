#include <cmath>
#include <stdexcept>
#include <vector>

#include "cg.hpp"
#include "csr.hpp"
#include "mini_test.hpp"

static double norm2(const std::vector<double>& v) {
    double s = 0.0;
    for (double x : v) s += x * x;
    return std::sqrt(s);
}

static double true_residual(const CsrMatrix& A, const std::vector<double>& b, const std::vector<double>& x) {
    const std::vector<double> Ax = csr_matvec(A, x);
    double s = 0.0;
    for (std::size_t i = 0; i < b.size(); ++i) s += (b[i] - Ax[i]) * (b[i] - Ax[i]);
    return std::sqrt(s);
}

// Tridiagonal (-1, 2, -1) scaled on both sides by d: entry (i, j) is d_i L_ij d_j.
static CsrMatrix scaled_laplace(std::size_t n, const std::vector<double>& d) {
    std::vector<Triplet> t;
    for (std::size_t i = 0; i < n; ++i) {
        if (i > 0) t.push_back({i, i - 1, -d[i] * d[i - 1]});
        t.push_back({i, i, 2.0 * d[i] * d[i]});
        if (i + 1 < n) t.push_back({i, i + 1, -d[i] * d[i + 1]});
    }
    return csr_from_triplets(n, n, t);
}

static CsrMatrix laplace(std::size_t n) { return scaled_laplace(n, std::vector<double>(n, 1.0)); }

TEST(assembly_sums_repeated_positions) {
    const CsrMatrix A = csr_from_triplets(2, 3, {{0, 2, 1.0}, {1, 0, 4.0}, {0, 0, 2.0}, {0, 2, 0.5}, {1, 1, -1.0}});
    CHECK_EQ(A.nnz(), std::size_t(4));
    CHECK(A.row_ptr == (std::vector<std::size_t>{0, 2, 4}));
    CHECK(A.col_idx == (std::vector<std::size_t>{0, 2, 0, 1}));
    CHECK_NEAR(csr_at(A, 0, 2), 1.5, 0.0);
    CHECK_NEAR(csr_at(A, 0, 0), 2.0, 0.0);
    CHECK_NEAR(csr_at(A, 0, 1), 0.0, 0.0);
    CHECK_NEAR(csr_at(A, 1, 0), 4.0, 0.0);
}

TEST(sorted_input_reads_back) {
    const CsrMatrix A = laplace(5);
    CHECK_EQ(A.nnz(), std::size_t(13));
    CHECK_NEAR(csr_at(A, 0, 0), 2.0, 0.0);
    CHECK_NEAR(csr_at(A, 3, 2), -1.0, 0.0);
    CHECK_NEAR(csr_at(A, 3, 4), -1.0, 0.0);
    CHECK_NEAR(csr_at(A, 0, 4), 0.0, 0.0);
    int thrown = 0;
    try {
        csr_at(A, 5, 0);
    } catch (const std::out_of_range&) {
        ++thrown;
    }
    CHECK_EQ(thrown, 1);
}

TEST(matvec_of_tridiagonal) {
    const std::vector<double> y = csr_matvec(laplace(5), {1.0, 2.0, 3.0, 4.0, 5.0});
    const std::vector<double> want{0.0, 0.0, 0.0, 0.0, 6.0};
    CHECK_EQ(y.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK_NEAR(y[i], want[i], 1e-15);
}

TEST(jacobi_solves_a_diagonal_system_in_one_step) {
    const CsrMatrix A = csr_from_triplets(4, 4, {{0, 0, 2.0}, {1, 1, 5.0}, {2, 2, 0.5}, {3, 3, 8.0}});
    const std::vector<double> b{1.0, 2.0, 3.0, 4.0};
    const CgResult r = pcg(A, b);
    CHECK(r.converged);
    CHECK_EQ(r.iterations, std::size_t(1));
    CHECK_NEAR(r.x[0], 0.5, 1e-14);
    CHECK_NEAR(r.x[1], 0.4, 1e-14);
    CHECK_NEAR(r.x[2], 6.0, 1e-14);
    CHECK_NEAR(r.x[3], 0.5, 1e-14);
}

TEST(poisson_without_preconditioner) {
    const std::size_t n = 30;
    const CsrMatrix A = laplace(n);
    std::vector<double> want(n);
    for (std::size_t i = 0; i < n; ++i) want[i] = std::sin(0.3 * double(i)) + 0.01 * double(i);
    const std::vector<double> b = csr_matvec(A, want);
    CgOptions opt;
    opt.jacobi = false;
    const CgResult r = pcg(A, b, opt);
    CHECK(r.converged);
    CHECK(r.iterations <= 60);
    CHECK(true_residual(A, b, r.x) <= 1e-10 * norm2(b));
    for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(r.x[i], want[i], 1e-7);
}

TEST(rescaled_poisson_with_jacobi) {
    const std::size_t n = 30;
    std::vector<double> d(n);
    for (std::size_t i = 0; i < n; ++i) d[i] = 1.0 + double(i % 4);
    const CsrMatrix A = scaled_laplace(n, d);
    std::vector<double> want(n);
    for (std::size_t i = 0; i < n; ++i) want[i] = std::cos(0.2 * double(i));
    const std::vector<double> b = csr_matvec(A, want);
    const CgResult r = pcg(A, b);
    CHECK(r.converged);
    const double res = true_residual(A, b, r.x);
    CHECK(res <= 1e-10 * norm2(b));
    CHECK_NEAR(r.residual_norm, res, 1e-6 * res + 1e-300);
    for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(r.x[i], want[i], 1e-7);
}

TEST(rejects_bad_shapes) {
    int n = 0;
    try {
        pcg(csr_from_triplets(2, 3, {}), {1.0, 1.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        pcg(laplace(3), {1.0, 1.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        CgOptions opt;
        opt.x0 = {1.0};
        pcg(laplace(3), {1.0, 1.0, 1.0}, opt);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        csr_matvec(laplace(3), {1.0, 2.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        csr_from_triplets(2, 2, {{2, 0, 1.0}});
    } catch (const std::out_of_range&) {
        ++n;
    }
    CHECK_EQ(n, 5);
}

TEST(iteration_limit_is_reported) {
    const std::size_t n = 30;
    const CsrMatrix A = laplace(n);
    std::vector<double> b(n, 1.0);
    CgOptions opt;
    opt.jacobi = false;
    opt.max_iter = 3;
    const CgResult r = pcg(A, b, opt);
    CHECK(!r.converged);
    CHECK_EQ(r.iterations, std::size_t(3));
    const double res = true_residual(A, b, r.x);
    CHECK_NEAR(r.residual_norm, res, 1e-6 * res);
}

TEST(zero_right_hand_side) {
    const CgResult r = pcg(laplace(4), std::vector<double>(4, 0.0));
    CHECK(r.converged);
    CHECK_EQ(r.iterations, std::size_t(0));
    CHECK_EQ(r.x.size(), std::size_t(4));
    for (double v : r.x) CHECK_EQ(v, 0.0);
    CHECK_EQ(r.residual_norm, 0.0);
}

TEST_MAIN

