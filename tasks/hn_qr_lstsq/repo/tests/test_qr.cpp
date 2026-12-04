#include <cmath>
#include <stdexcept>
#include <vector>

#include "householder.hpp"
#include "lstsq.hpp"
#include "matrix.hpp"
#include "mini_test.hpp"

static void expect_matrix(const Matrix& got, const Matrix& want, double eps) {
    CHECK_EQ(got.rows, want.rows);
    CHECK_EQ(got.cols, want.cols);
    for (std::size_t e = 0; e < want.a.size(); ++e) CHECK_NEAR(got.a[e], want.a[e], eps);
}

static Matrix sample() {
    return Matrix::of(5, 3, {-2.0, 1.0, 3.0, 1.0, 4.0, -1.0, 0.0, 2.0, 2.0, 3.0, -1.0, 1.0, 1.0, 1.0, -2.0});
}

TEST(factor_reconstructs_a_general_matrix) {
    const Matrix A = sample();
    const QRFactor F = qr_factor(A);
    const Matrix R = r_factor(F);
    const Matrix Q = thin_q(F);
    CHECK_EQ(R.rows, std::size_t(3));
    CHECK_EQ(Q.rows, std::size_t(5));
    CHECK_EQ(Q.cols, std::size_t(3));
    expect_matrix(mat_mul(Q, R), A, 1e-12);
    expect_matrix(mat_mul(transposed(Q), Q), identity(3), 1e-12);
}

TEST(triangular_input_is_factored) {
    const Matrix A = Matrix::of(3, 2, {3.0, 1.0, 0.0, 2.0, 0.0, 0.0});
    const QRFactor F = qr_factor(A);
    const Matrix R = r_factor(F);
    CHECK_NEAR(std::fabs(R.at(0, 0)), 3.0, 1e-14);
    CHECK_NEAR(std::fabs(R.at(0, 1)), 1.0, 1e-14);
    CHECK_NEAR(std::fabs(R.at(1, 1)), 2.0, 1e-14);
    CHECK_EQ(R.at(1, 0), 0.0);
    expect_matrix(mat_mul(thin_q(F), R), A, 1e-14);
}

TEST(q_and_qt_are_inverse) {
    const QRFactor F = qr_factor(sample());
    const Matrix B = Matrix::of(5, 2, {1.0, 0.5, -2.0, 3.0, 0.0, 1.0, 4.0, -1.0, 2.0, 2.0});
    expect_matrix(apply_q(F, apply_qt(F, B)), B, 1e-12);
    expect_matrix(apply_qt(F, apply_q(F, B)), B, 1e-12);
    // Q^T A is R on top of zeros.
    const Matrix T = apply_qt(F, sample());
    const Matrix R = r_factor(F);
    for (std::size_t i = 0; i < 5; ++i)
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(T.at(i, j), i < 3 ? R.at(i, j) : 0.0, 1e-12);
}

TEST(straight_line_fit) {
    const Matrix A = Matrix::of(5, 2, {1.0, 0.0, 1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0});
    const std::vector<double> b{1.0, 3.0, 2.0, 5.0, 4.0};
    const LstsqResult r = lstsq(A, b);
    CHECK_EQ(r.x.size(), std::size_t(2));
    CHECK_NEAR(r.x[0], 1.4, 1e-12);
    CHECK_NEAR(r.x[1], 0.8, 1e-12);
    const std::vector<double> want{-0.4, 0.8, -1.0, 1.2, -0.6};
    CHECK_EQ(r.residual.size(), std::size_t(5));
    for (std::size_t i = 0; i < 5; ++i) CHECK_NEAR(r.residual[i], want[i], 1e-12);
    CHECK_NEAR(r.residual_norm, std::sqrt(3.6), 1e-12);
}

TEST(square_system_is_solved_exactly) {
    const Matrix A = Matrix::of(3, 3, {2.0, 1.0, 1.0, 1.0, 3.0, 2.0, 1.0, 0.0, 0.0});
    const LstsqResult r = lstsq(A, {3.0, 1.0, 1.0});
    CHECK_NEAR(r.x[0], 1.0, 1e-12);
    CHECK_NEAR(r.x[1], -2.0, 1e-12);
    CHECK_NEAR(r.x[2], 3.0, 1e-12);
    CHECK(r.residual_norm <= 1e-13);
}

TEST(rejects_bad_input) {
    int n = 0;
    try {
        qr_factor(Matrix(2, 3));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        qr_factor(Matrix());
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        lstsq(sample(), {1.0, 2.0});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        apply_qt(qr_factor(sample()), Matrix(4, 1));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 4);
}

TEST(dependent_columns_are_rejected) {
    int n = 0;
    try {
        lstsq(Matrix::of(3, 2, {1.0, 1.0, 2.0, 2.0, 3.0, 3.0}), {1.0, 2.0, 3.0});
    } catch (const std::domain_error&) {
        ++n;
    }
    try {
        lstsq(Matrix::of(4, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 9.0, 7.0, 8.0, 15.0, 1.0, 0.0, 1.0}), {1.0, 0.0, 0.0, 0.0});
    } catch (const std::domain_error&) {
        ++n;
    }
    CHECK_EQ(n, 2);
}

TEST(single_column_projection) {
    const LstsqResult r = lstsq(Matrix::of(3, 1, {1.0, 2.0, 2.0}), {3.0, 0.0, 0.0});
    CHECK_NEAR(r.x[0], 1.0 / 3.0, 1e-14);
    CHECK_NEAR(r.residual[0], 8.0 / 3.0, 1e-14);
    CHECK_NEAR(r.residual[1], -2.0 / 3.0, 1e-14);
    CHECK_NEAR(r.residual[2], -2.0 / 3.0, 1e-14);
    CHECK_NEAR(r.residual_norm, std::sqrt(8.0), 1e-14);
}

TEST(r_is_exactly_triangular) {
    const Matrix R = r_factor(qr_factor(sample()));
    CHECK_EQ(R.cols, std::size_t(3));
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < i; ++j) CHECK_EQ(R.at(i, j), 0.0);
}

TEST_MAIN

