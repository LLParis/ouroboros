#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "householder.hpp"
#include "lstsq.hpp"
#include "matrix.hpp"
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

static double max_abs(const Matrix& A) {
    double m = 0.0;
    for (double v : A.a) m = std::fmax(m, std::fabs(v));
    return m;
}

static void expect_finite(const Matrix& A) {
    for (double v : A.a) CHECK(std::isfinite(v));
}

static void expect_matrix(const Matrix& got, const Matrix& want, double eps) {
    CHECK_EQ(got.rows, want.rows);
    CHECK_EQ(got.cols, want.cols);
    for (std::size_t e = 0; e < want.a.size(); ++e) CHECK_NEAR(got.a[e], want.a[e], eps);
}

// Checks every stated property of a factorization of A.
static void expect_factorization(const Matrix& A) {
    const QRFactor F = qr_factor(A);
    const Matrix R = r_factor(F);
    const Matrix Q = thin_q(F);
    expect_finite(R);
    expect_finite(Q);
    for (std::size_t i = 0; i < R.rows; ++i)
        for (std::size_t j = 0; j < i; ++j) CHECK_EQ(R.at(i, j), 0.0);
    const double scale = max_abs(A);
    expect_matrix(mat_mul(Q, R), A, 1e-12 * scale);
    expect_matrix(mat_mul(transposed(Q), Q), identity(A.cols), 1e-12);
}

static Matrix scrambled(std::size_t r, std::size_t c, std::uint64_t seed) {
    Matrix m(r, c);
    std::uint64_t s = seed * 2654435761ULL + 31337;
    for (double& v : m.a) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        v = double((s >> 33) % 2000) / 1000.0 - 1.0;
    }
    return m;
}

// Orthonormal 8 x 8 Sylvester-Hadamard matrix.
static Matrix hadamard8() {
    Matrix H(8, 8);
    for (std::size_t i = 0; i < 8; ++i)
        for (std::size_t j = 0; j < 8; ++j) H.at(i, j) = (__builtin_popcount(unsigned(i & j)) % 2 ? -1.0 : 1.0) / std::sqrt(8.0);
    return H;
}

static double norm(const std::vector<double>& v) {
    long double s = 0.0L;
    for (double x : v) s += static_cast<long double>(x) * x;
    return static_cast<double>(std::sqrt(s));
}

TEST(columns_almost_along_an_axis) {
    expect_factorization(Matrix::of(4, 3, {1.0, 2.0, 0.5, 1e-7, 1.0, -1.0, 1e-7, 3.0, 2.0, 0.0, -1.0, 1.0}));
    expect_factorization(Matrix::of(3, 2, {5.0, 1.0, 1e-9, 1.0, -2e-9, 2.0}));
    // After the first step the second column is nearly along the second axis.
    expect_factorization(Matrix::of(4, 2, {-1.0, 0.0, 0.0, 4.0, 0.0, 3e-8, 0.0, 1e-8}));
}

TEST(identity_and_triangular_inputs) {
    for (std::size_t n : {1u, 3u, 6u}) {
        const QRFactor F = qr_factor(identity(n));
        const Matrix R = r_factor(F);
        for (std::size_t i = 0; i < n; ++i) CHECK_NEAR(std::fabs(R.at(i, i)), 1.0, 1e-15);
        expect_factorization(identity(n));
    }
    Matrix T(6, 3);
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = i; j < 3; ++j) T.at(i, j) = 1.0 + double(i + 2 * j);
    expect_factorization(T);
    const LstsqResult r = lstsq(T, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0});
    CHECK_NEAR(r.residual_norm, std::sqrt(16.0 + 25.0 + 36.0), 1e-12);
}

TEST(zero_and_repeated_columns_factor_cleanly) {
    Matrix Z = scrambled(5, 3, 4);
    for (std::size_t i = 0; i < 5; ++i) Z.at(i, 1) = 0.0;
    expect_factorization(Z);
    CHECK_NEAR(r_factor(qr_factor(Z)).at(1, 1), 0.0, 0.0);
    Matrix D = scrambled(6, 3, 5);
    for (std::size_t i = 0; i < 6; ++i) D.at(i, 2) = D.at(i, 0);
    expect_factorization(D);
    CHECK(std::fabs(r_factor(qr_factor(D)).at(2, 2)) <= 1e-14);
    expect_factorization(Matrix(4, 2));
    Matrix first_zero = scrambled(4, 3, 6);
    for (std::size_t i = 0; i < 4; ++i) first_zero.at(i, 0) = 0.0;
    expect_factorization(first_zero);
}

TEST(diagonal_of_r_measures_new_directions) {
    // Column 1 = 2 * column 0 + (0, 0, 3, 4): distance 5 from the span of column 0.
    const Matrix A = Matrix::of(4, 2, {1.0, 2.0, 2.0, 4.0, 0.0, 3.0, 0.0, 4.0});
    const Matrix R = r_factor(qr_factor(A));
    CHECK_NEAR(std::fabs(R.at(0, 0)), std::sqrt(5.0), 1e-14);
    CHECK_NEAR(std::fabs(R.at(1, 1)), 5.0, 1e-13);
}

TEST(extreme_scales) {
    const Matrix A = scrambled(7, 4, 8);
    const QRFactor F = qr_factor(A);
    const Matrix R = r_factor(F), Q = thin_q(F);
    for (double s : {1e200, 1e-200, 1e150, 1e-150}) {
        Matrix S = A;
        for (double& v : S.a) v *= s;
        const QRFactor G = qr_factor(S);
        const Matrix RS = r_factor(G), QS = thin_q(G);
        expect_finite(RS);
        expect_finite(QS);
        for (std::size_t e = 0; e < R.a.size(); ++e) CHECK_NEAR(RS.a[e] / s, R.a[e], 1e-12 * max_abs(R));
        expect_matrix(QS, Q, 1e-12);
        std::vector<double> b(7);
        for (std::size_t i = 0; i < 7; ++i) b[i] = s * (1.0 + 0.1 * double(i));
        std::vector<double> b1(7);
        for (std::size_t i = 0; i < 7; ++i) b1[i] = 1.0 + 0.1 * double(i);
        const LstsqResult r = lstsq(S, b), r1 = lstsq(A, b1);
        for (std::size_t j = 0; j < 4; ++j) CHECK_NEAR(r.x[j], r1.x[j], 1e-10 * (1.0 + std::fabs(r1.x[j])));
        CHECK(std::isfinite(r.residual_norm));
        CHECK_NEAR(r.residual_norm / s, r1.residual_norm, 1e-10 * r1.residual_norm);
    }
}

TEST(applying_q_to_blocks) {
    const Matrix A = scrambled(6, 3, 11);
    const QRFactor F = qr_factor(A);
    const Matrix Q = apply_q(F, identity(6));
    expect_matrix(mat_mul(transposed(Q), Q), identity(6), 1e-13);
    const Matrix B = scrambled(6, 4, 12);
    expect_matrix(apply_qt(F, B), mat_mul(transposed(Q), B), 1e-13);
    expect_matrix(apply_q(F, B), mat_mul(Q, B), 1e-13);
    const Matrix T = apply_qt(F, A);
    const Matrix R = r_factor(F);
    for (std::size_t i = 0; i < 6; ++i)
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(T.at(i, j), i < 3 ? R.at(i, j) : 0.0, 1e-13);
    // The first n columns of the full Q are thin_q.
    const Matrix thin = thin_q(F);
    for (std::size_t i = 0; i < 6; ++i)
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(thin.at(i, j), Q.at(i, j), 1e-15);
    CHECK_EQ(throws<std::invalid_argument>([&] { apply_q(F, Matrix(5, 2)); }), 1);
    CHECK_EQ(throws<std::invalid_argument>([&] { apply_qt(F, Matrix(7, 1)); }), 1);
}

TEST(known_least_squares_solution) {
    // A = H[:, 0:3] * R0 and b = A x* + H[:, 3:8] c, so x* is the minimizer and |c| the residual.
    const Matrix H = hadamard8();
    const Matrix R0 = Matrix::of(3, 3, {2.0, -1.0, 0.5, 0.0, 1.5, 2.0, 0.0, 0.0, -3.0});
    Matrix H0(8, 3);
    for (std::size_t i = 0; i < 8; ++i)
        for (std::size_t j = 0; j < 3; ++j) H0.at(i, j) = H.at(i, j);
    const Matrix A = mat_mul(H0, R0);
    const std::vector<double> xs{1.0, -2.0, 0.25};
    const std::vector<double> c{0.5, -1.0, 2.0, 0.0, 1.5};
    std::vector<double> b(8), want_r(8);
    for (std::size_t i = 0; i < 8; ++i) {
        double ax = 0.0, rr = 0.0;
        for (std::size_t j = 0; j < 3; ++j) ax += A.at(i, j) * xs[j];
        for (std::size_t j = 0; j < 5; ++j) rr += H.at(i, 3 + j) * c[j];
        b[i] = ax + rr;
        want_r[i] = rr;
    }
    const LstsqResult r = lstsq(A, b);
    for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(r.x[j], xs[j], 1e-12);
    for (std::size_t i = 0; i < 8; ++i) CHECK_NEAR(r.residual[i], want_r[i], 1e-12);
    CHECK_NEAR(r.residual_norm, norm(c), 1e-12);
}

TEST(residual_is_b_minus_a_x) {
    const Matrix A = scrambled(10, 4, 21);
    std::vector<double> b(10);
    for (std::size_t i = 0; i < 10; ++i) b[i] = std::sin(double(i)) * 2.0;
    const LstsqResult r = lstsq(A, b);
    CHECK_EQ(r.residual.size(), std::size_t(10));
    for (std::size_t i = 0; i < 10; ++i) {
        double ax = 0.0;
        for (std::size_t j = 0; j < 4; ++j) ax += A.at(i, j) * r.x[j];
        CHECK_NEAR(r.residual[i], b[i] - ax, 1e-12);
    }
    CHECK_NEAR(r.residual_norm, norm(r.residual), 1e-12);
    // The residual is orthogonal to every column.
    for (std::size_t j = 0; j < 4; ++j) {
        double s = 0.0;
        for (std::size_t i = 0; i < 10; ++i) s += A.at(i, j) * r.residual[i];
        CHECK_NEAR(s, 0.0, 1e-12);
    }
}

TEST(rank_test_ignores_scale) {
    // Well-conditioned but tiny: must be accepted.
    Matrix tiny = scrambled(6, 3, 31);
    for (double& v : tiny.a) v *= 1e-12;
    std::vector<double> b(6, 1e-12);
    const LstsqResult r = lstsq(tiny, b);
    Matrix unit = scrambled(6, 3, 31);
    const LstsqResult u = lstsq(unit, std::vector<double>(6, 1.0));
    for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(r.x[j], u.x[j], 1e-9 * (1.0 + std::fabs(u.x[j])));
    // Huge with an exactly dependent column: must be rejected.
    Matrix big = Matrix::of(5, 3, {3.0, 1.0, 0.0, 1.0, 7.0, 0.0, 4.0, 2.0, 0.0, 1.0, 5.0, 0.0, 9.0, 3.0, 0.0});
    for (std::size_t i = 0; i < 5; ++i) {
        big.at(i, 0) *= 1.0e8 / 3.0;
        big.at(i, 1) *= 1.0e8 / 7.0;
        big.at(i, 2) = 3.0 * big.at(i, 0) - big.at(i, 1);
    }
    CHECK_EQ(throws<std::domain_error>([&] { lstsq(big, std::vector<double>(5, 1.0)); }), 1);
    // A clearly independent but nearly dependent column is accepted.
    Matrix near = scrambled(6, 3, 33);
    for (std::size_t i = 0; i < 6; ++i) near.at(i, 2) = near.at(i, 0) + 1e-6 * double(i % 2 ? 1 : -1);
    CHECK_EQ(throws<std::domain_error>([&] { lstsq(near, std::vector<double>(6, 1.0)); }), 0);
}

TEST(zero_column_is_rank_deficient) {
    Matrix Z = scrambled(5, 3, 41);
    for (std::size_t i = 0; i < 5; ++i) Z.at(i, 2) = 0.0;
    CHECK_EQ(throws<std::domain_error>([&] { lstsq(Z, std::vector<double>(5, 1.0)); }), 1);
    Matrix Y = scrambled(5, 3, 42);
    for (std::size_t i = 0; i < 5; ++i) Y.at(i, 0) = 0.0;
    CHECK_EQ(throws<std::domain_error>([&] { lstsq(Y, std::vector<double>(5, 1.0)); }), 1);
}

TEST(consistent_tall_system) {
    const Matrix A = scrambled(9, 4, 51);
    const std::vector<double> xs{0.5, -1.0, 2.0, 3.0};
    std::vector<double> b(9, 0.0);
    for (std::size_t i = 0; i < 9; ++i)
        for (std::size_t j = 0; j < 4; ++j) b[i] += A.at(i, j) * xs[j];
    const LstsqResult r = lstsq(A, b);
    for (std::size_t j = 0; j < 4; ++j) CHECK_NEAR(r.x[j], xs[j], 1e-11);
    CHECK(r.residual_norm <= 1e-13 * norm(b));
    for (double v : r.residual) CHECK(std::fabs(v) <= 1e-13 * norm(b));
}

TEST(columns_of_very_different_lengths) {
    Matrix A = scrambled(8, 3, 61);
    const double scales[3] = {1e-8, 1.0, 1e8};
    for (std::size_t i = 0; i < 8; ++i)
        for (std::size_t j = 0; j < 3; ++j) A.at(i, j) *= scales[j];
    std::vector<double> b(8);
    for (std::size_t i = 0; i < 8; ++i) b[i] = std::cos(double(i));
    const LstsqResult r = lstsq(A, b);
    Matrix U = scrambled(8, 3, 61);
    const LstsqResult u = lstsq(U, b);
    for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(r.x[j] * scales[j], u.x[j], 1e-9 * (1.0 + std::fabs(u.x[j])));
    CHECK_NEAR(r.residual_norm, u.residual_norm, 1e-10);
    // The residual is orthogonal to every column, relative to that column's length.
    for (std::size_t j = 0; j < 3; ++j) {
        double s = 0.0, len = 0.0;
        for (std::size_t i = 0; i < 8; ++i) {
            s += A.at(i, j) * r.residual[i];
            len += A.at(i, j) * A.at(i, j);
        }
        CHECK(std::fabs(s) <= 1e-10 * std::sqrt(len) * norm(b));
    }
}

TEST(rejects_bad_arguments) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += throws<std::invalid_argument>([] { qr_factor(Matrix(3, 4)); });
    n += throws<std::invalid_argument>([] { qr_factor(Matrix(0, 0)); });
    n += throws<std::invalid_argument>([&] { qr_factor(Matrix::of(2, 1, {1.0, nan})); });
    n += throws<std::invalid_argument>([&] { qr_factor(Matrix::of(2, 1, {inf, 1.0})); });
    n += throws<std::invalid_argument>([&] { lstsq(Matrix::of(2, 1, {1.0, 1.0}), {1.0, inf}); });
    n += throws<std::invalid_argument>([&] { lstsq(Matrix::of(2, 1, {1.0, 1.0}), {1.0, 2.0, 3.0}); });
    n += throws<std::invalid_argument>([&] { lstsq(Matrix::of(1, 2, {1.0, 1.0}), {1.0}); });
    CHECK_EQ(n, 7);
}

TEST_MAIN

