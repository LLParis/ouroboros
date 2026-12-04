#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "cg.hpp"
#include "csr.hpp"
#include "mini_test.hpp"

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

struct Lcg {
    std::uint64_t s;
    explicit Lcg(std::uint64_t seed) : s(seed * 2654435761ULL + 12345) {}
    std::uint64_t next() {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        return s >> 33;
    }
};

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

static void check_invariants(const CsrMatrix& A) {
    CHECK_EQ(A.row_ptr.size(), A.rows + 1);
    CHECK_EQ(A.row_ptr[0], std::size_t(0));
    CHECK_EQ(A.row_ptr[A.rows], A.nnz());
    CHECK_EQ(A.col_idx.size(), A.nnz());
    for (std::size_t i = 0; i < A.rows; ++i) {
        CHECK(A.row_ptr[i] <= A.row_ptr[i + 1]);
        for (std::size_t k = A.row_ptr[i]; k < A.row_ptr[i + 1]; ++k) {
            CHECK(A.col_idx[k] < A.cols);
            CHECK(A.values[k] != 0.0);
            if (k > A.row_ptr[i]) CHECK(A.col_idx[k - 1] < A.col_idx[k]);
        }
    }
}

// Five-point Laplacian on an m x m grid, rows scaled on both sides by d.
static CsrMatrix poisson2d(std::size_t m, const std::vector<double>& d) {
    std::vector<Triplet> t;
    const std::size_t n = m * m;
    for (std::size_t i = 0; i < m; ++i)
        for (std::size_t j = 0; j < m; ++j) {
            const std::size_t k = i * m + j;
            t.push_back({k, k, 4.0 * d[k] * d[k]});
            if (i > 0) t.push_back({k, k - m, -d[k] * d[k - m]});
            if (i + 1 < m) t.push_back({k, k + m, -d[k] * d[k + m]});
            if (j > 0) t.push_back({k, k - 1, -d[k] * d[k - 1]});
            if (j + 1 < m) t.push_back({k, k + 1, -d[k] * d[k + 1]});
        }
    return csr_from_triplets(n, n, t);
}

static CsrMatrix scaled_laplace(std::size_t n, const std::vector<double>& d) {
    std::vector<Triplet> t;
    for (std::size_t i = n; i-- > 0;) {
        if (i + 1 < n) t.push_back({i, i + 1, -d[i] * d[i + 1]});
        t.push_back({i, i, 2.0 * d[i] * d[i]});
        if (i > 0) t.push_back({i, i - 1, -d[i] * d[i - 1]});
    }
    return csr_from_triplets(n, n, t);
}

TEST(assembly_matches_dense_accumulation) {
    const std::size_t rows = 25, cols = 18;
    Lcg g(7);
    std::vector<Triplet> t;
    std::vector<double> dense(rows * cols, 0.0);
    for (int e = 0; e < 400; ++e) {
        const std::size_t i = g.next() % rows, j = g.next() % cols;
        const double v = double(int(g.next() % 17) - 8) / 8.0;
        t.push_back({i, j, v});
        dense[i * cols + j] += v;
    }
    const CsrMatrix A = csr_from_triplets(rows, cols, t);
    check_invariants(A);
    std::size_t nonzero = 0;
    for (double v : dense) nonzero += (v != 0.0);
    CHECK_EQ(A.nnz(), nonzero);
    for (std::size_t i = 0; i < rows; ++i)
        for (std::size_t j = 0; j < cols; ++j) CHECK_EQ(csr_at(A, i, j), dense[i * cols + j]);
    std::vector<double> x(cols);
    for (std::size_t j = 0; j < cols; ++j) x[j] = 1.0 + 0.25 * double(j);
    const std::vector<double> y = csr_matvec(A, x);
    CHECK_EQ(y.size(), rows);
    for (std::size_t i = 0; i < rows; ++i) {
        double s = 0.0;
        for (std::size_t j = 0; j < cols; ++j) s += dense[i * cols + j] * x[j];
        CHECK_NEAR(y[i], s, 1e-12);
    }
}

TEST(empty_rows_keep_a_valid_layout) {
    const CsrMatrix A = csr_from_triplets(6, 4, {{3, 2, 5.0}, {1, 0, 1.0}, {1, 3, 2.0}, {3, 0, -1.0}});
    check_invariants(A);
    CHECK(A.row_ptr == (std::vector<std::size_t>{0, 0, 2, 2, 4, 4, 4}));
    CHECK_NEAR(csr_at(A, 3, 0), -1.0, 0.0);
    CHECK_NEAR(csr_at(A, 3, 2), 5.0, 0.0);
    CHECK_NEAR(csr_at(A, 5, 3), 0.0, 0.0);
    const std::vector<double> y = csr_matvec(A, {1.0, 2.0, 3.0, 4.0});
    CHECK(y == (std::vector<double>{0.0, 9.0, 0.0, 14.0, 0.0, 0.0}));
}

TEST(cancelled_contributions_are_not_stored) {
    const CsrMatrix A =
        csr_from_triplets(3, 3, {{0, 0, 1.5}, {2, 1, 3.0}, {0, 0, -1.5}, {1, 1, 0.0}, {1, 0, 2.0}, {2, 1, -3.0}});
    check_invariants(A);
    CHECK_EQ(A.nnz(), std::size_t(1));
    CHECK(A.row_ptr == (std::vector<std::size_t>{0, 0, 1, 1}));
    CHECK_NEAR(csr_at(A, 1, 0), 2.0, 0.0);
    CHECK_NEAR(csr_at(A, 0, 0), 0.0, 0.0);
}

TEST(rectangular_and_empty_shapes) {
    const CsrMatrix A = csr_from_triplets(2, 3, {{1, 2, 1.0}, {0, 0, 2.0}, {0, 2, -1.0}, {1, 1, 3.0}});
    const std::vector<double> y = csr_matvec(A, {1.0, 2.0, 3.0});
    CHECK(y == (std::vector<double>{-1.0, 9.0}));
    CHECK_EQ(throws<std::invalid_argument>([&] { csr_matvec(A, {1.0, 2.0}); }), 1);
    const CsrMatrix tall = csr_from_triplets(3, 0, {});
    check_invariants(tall);
    CHECK(csr_matvec(tall, {}) == (std::vector<double>{0.0, 0.0, 0.0}));
    const CsrMatrix wide = csr_from_triplets(0, 3, {});
    check_invariants(wide);
    CHECK(csr_matvec(wide, {1.0, 2.0, 3.0}).empty());
    const CsrMatrix none = csr_from_triplets(0, 0, {});
    check_invariants(none);
    const CgResult r = pcg(none, {});
    CHECK(r.converged);
    CHECK(r.x.empty());
    CHECK_EQ(r.iterations, std::size_t(0));
}

TEST(bad_entries_and_indices_are_rejected) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += throws<std::out_of_range>([] { csr_from_triplets(3, 2, {{0, 2, 1.0}}); });
    n += throws<std::out_of_range>([] { csr_from_triplets(3, 2, {{3, 0, 1.0}}); });
    n += throws<std::out_of_range>([] { csr_from_triplets(0, 2, {{0, 0, 1.0}}); });
    n += throws<std::invalid_argument>([&] { csr_from_triplets(2, 2, {{0, 0, nan}}); });
    n += throws<std::invalid_argument>([&] { csr_from_triplets(2, 2, {{1, 1, -inf}}); });
    const CsrMatrix A = csr_from_triplets(2, 3, {{0, 0, 1.0}});
    n += throws<std::out_of_range>([&] { csr_at(A, 0, 3); });
    n += throws<std::out_of_range>([&] { csr_at(A, 2, 0); });
    n += throws<std::invalid_argument>([&] { csr_diagonal(A); });
    CHECK_EQ(n, 8);
}

TEST(diagonal_systems_take_one_iteration) {
    const std::size_t n = 50;
    std::vector<Triplet> t;
    std::vector<double> d(n), b(n);
    for (std::size_t i = n; i-- > 0;) {
        d[i] = 0.5 + 0.37 * double(i);
        b[i] = std::sin(double(i)) * 3.0;
        t.push_back({i, i, 0.5 * d[i]});
        t.push_back({i, i, 0.5 * d[i]});
    }
    const CsrMatrix A = csr_from_triplets(n, n, t);
    const CgResult r = pcg(A, b);
    CHECK(r.converged);
    CHECK_EQ(r.iterations, std::size_t(1));
    for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(r.x[i], b[i] / d[i], 1e-14 * std::fabs(b[i] / d[i]) + 1e-300);
    // A multiple of the identity converges in one plain step, also when that step is the last allowed one.
    std::vector<Triplet> s;
    for (std::size_t i = 0; i < 6; ++i) s.push_back({i, i, 2.0});
    CgOptions opt;
    opt.jacobi = false;
    opt.max_iter = 1;
    const CgResult q = pcg(csr_from_triplets(6, 6, s), {1.0, -2.0, 3.0, 0.5, 0.25, 8.0}, opt);
    CHECK_EQ(q.iterations, std::size_t(1));
    CHECK(q.converged);
    CHECK_NEAR(q.x[5], 4.0, 1e-15);
}

TEST(tolerance_is_relative_to_the_right_hand_side) {
    const std::size_t m = 20, n = m * m;
    const CsrMatrix A = poisson2d(m, std::vector<double>(n, 1.0));
    std::vector<double> b(n);
    for (std::size_t k = 0; k < n; ++k) b[k] = 1.0 + std::sin(0.1 * double(k));
    CgOptions opt;
    opt.jacobi = false;
    opt.rtol = 1e-8;
    opt.x0.resize(n);
    for (std::size_t k = 0; k < n; ++k) opt.x0[k] = ((k / m + k % m) % 2 == 0) ? 100.0 : -100.0;
    const CgResult r = pcg(A, b, opt);
    CHECK(r.converged);
    const double res = true_residual(A, b, r.x);
    CHECK(res <= 1e-8 * norm2(b));
    CHECK_NEAR(r.residual_norm, res, 1e-6 * res);
}

TEST(exact_initial_guess_needs_no_iteration) {
    const std::size_t n = 12;
    std::vector<double> d(n, 1.0);
    const CsrMatrix A = scaled_laplace(n, d);
    std::vector<double> want(n);
    for (std::size_t i = 0; i < n; ++i) want[i] = double(int(i * 7 % 5) - 2);
    const std::vector<double> b = csr_matvec(A, want);
    CgOptions opt;
    opt.x0 = want;
    const CgResult r = pcg(A, b, opt);
    CHECK(r.converged);
    CHECK_EQ(r.iterations, std::size_t(0));
    CHECK(r.x == want);
    CHECK_EQ(r.residual_norm, 0.0);
}

TEST(zero_right_hand_side_gives_exact_zero) {
    const std::size_t n = 10;
    const CsrMatrix A = scaled_laplace(n, std::vector<double>(n, 1.5));
    CgOptions opt;
    opt.x0.assign(n, 3.0);
    for (bool jacobi : {true, false}) {
        opt.jacobi = jacobi;
        const CgResult r = pcg(A, std::vector<double>(n, 0.0), opt);
        CHECK(r.converged);
        CHECK_EQ(r.iterations, std::size_t(0));
        CHECK_EQ(r.residual_norm, 0.0);
        CHECK_EQ(r.x.size(), n);
        for (double v : r.x) CHECK_EQ(v, 0.0);
    }
}

TEST(matrices_that_are_not_positive_definite) {
    const std::vector<double> ones{1.0, 1.0};
    CgOptions plain;
    plain.jacobi = false;
    int n = 0;
    const CsrMatrix minus_i = csr_from_triplets(2, 2, {{0, 0, -1.0}, {1, 1, -1.0}});
    n += throws<std::domain_error>([&] { pcg(minus_i, ones, plain); });
    n += throws<std::domain_error>([&] { pcg(minus_i, ones); });
    const CsrMatrix saddle = csr_from_triplets(2, 2, {{0, 0, 1.0}, {1, 1, -1.0}});
    n += throws<std::domain_error>([&] { pcg(saddle, ones, plain); });
    const CsrMatrix indefinite = csr_from_triplets(2, 2, {{0, 0, 1.0}, {0, 1, 2.0}, {1, 0, 2.0}, {1, 1, 1.0}});
    n += throws<std::domain_error>([&] { pcg(indefinite, {1.0, 0.0}, plain); });
    n += throws<std::domain_error>([&] { pcg(indefinite, {1.0, 0.0}); });
    const CsrMatrix hole = csr_from_triplets(2, 2, {{0, 0, 1.0}, {0, 1, 0.5}, {1, 0, 0.5}});
    n += throws<std::domain_error>([&] { pcg(hole, ones); });
    const CsrMatrix zero_diag = csr_from_triplets(3, 3, {{0, 0, 1.0}, {1, 1, 0.0}, {1, 1, 0.0}, {2, 2, 1.0}});
    n += throws<std::domain_error>([&] { pcg(zero_diag, {1.0, 1.0, 1.0}); });
    CHECK_EQ(n, 7);
}

TEST(reported_residual_is_the_plain_residual) {
    const std::size_t n = 40;
    std::vector<double> d(n);
    for (std::size_t i = 0; i < n; ++i) d[i] = 0.5 + double((i * 3) % 7);
    const CsrMatrix A = scaled_laplace(n, d);
    std::vector<double> b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = std::cos(double(i));
    for (std::size_t limit : {2u, 5u, 9u}) {
        CgOptions opt;
        opt.max_iter = limit;
        const CgResult r = pcg(A, b, opt);
        CHECK(!r.converged);
        CHECK_EQ(r.iterations, std::size_t(limit));
        const double res = true_residual(A, b, r.x);
        CHECK_NEAR(r.residual_norm, res, 1e-9 * res);
    }
    CgOptions none;
    none.max_iter = 0;
    none.x0.assign(n, 1.0);
    const CgResult z = pcg(A, b, none);
    CHECK_EQ(z.iterations, std::size_t(0));
    CHECK(!z.converged);
    CHECK(z.x == none.x0);
    CHECK_NEAR(z.residual_norm, true_residual(A, b, none.x0), 1e-12 * z.residual_norm);
}

TEST(absolute_tolerance) {
    const std::size_t n = 40;
    std::vector<double> d(n);
    for (std::size_t i = 0; i < n; ++i) d[i] = 1.0 + 0.5 * double(i % 3);
    const CsrMatrix A = scaled_laplace(n, d);
    std::vector<double> b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = 1.0 + double(i % 5);
    CgOptions opt;
    opt.rtol = 0.0;
    opt.atol = 1e-6;
    const CgResult r = pcg(A, b, opt);
    CHECK(r.converged);
    const double res = true_residual(A, b, r.x);
    CHECK(res <= 1e-6);
    CHECK(r.residual_norm <= 1e-6);
    CHECK_NEAR(r.residual_norm, res, 1e-6 * res);
    // A huge absolute tolerance accepts the initial guess.
    opt.atol = 1e10;
    const CgResult q = pcg(A, b, opt);
    CHECK(q.converged);
    CHECK_EQ(q.iterations, std::size_t(0));
}

TEST(preconditioned_poisson_in_two_dimensions) {
    const std::size_t m = 16, n = m * m;
    std::vector<double> d(n);
    for (std::size_t k = 0; k < n; ++k) d[k] = 1.0 + double((k * 5) % 9) / 2.0;
    const CsrMatrix A = poisson2d(m, d);
    std::vector<double> want(n);
    for (std::size_t k = 0; k < n; ++k) want[k] = std::sin(0.05 * double(k)) + 1.0;
    const std::vector<double> b = csr_matvec(A, want);
    const CgResult r = pcg(A, b);
    CHECK(r.converged);
    CHECK(r.iterations <= 200);
    const double res = true_residual(A, b, r.x);
    CHECK(res <= 1e-10 * norm2(b));
    CHECK_NEAR(r.residual_norm, res, 1e-6 * res + 1e-300);
    for (std::size_t k = 0; k < n; ++k) CHECK_NEAR(r.x[k], want[k], 1e-7);
}

TEST_MAIN

