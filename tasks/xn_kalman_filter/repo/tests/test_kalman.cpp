#include <cmath>
#include <stdexcept>

#include "cholesky.hpp"
#include "kalman.hpp"
#include "mini_test.hpp"
#include "model.hpp"

static void expect_matrix(const Matrix& got, const Matrix& want, double eps) {
    CHECK_EQ(got.rows, want.rows);
    CHECK_EQ(got.cols, want.cols);
    for (std::size_t e = 0; e < want.a.size(); ++e) CHECK_NEAR(got.a[e], want.a[e], eps);
}

static const double kLog2Pi = std::log(2.0 * std::acos(-1.0));

TEST(cholesky_of_small_matrices) {
    expect_matrix(cholesky(Matrix::of(2, 2, {4.0, 2.0, 2.0, 3.0})), Matrix::of(2, 2, {2.0, 0.0, 1.0, std::sqrt(2.0)}),
                  1e-12);
    const Matrix A = Matrix::of(3, 3, {4.0, 12.0, -16.0, 12.0, 37.0, -43.0, -16.0, -43.0, 98.0});
    expect_matrix(cholesky(A), Matrix::of(3, 3, {2.0, 0.0, 0.0, 6.0, 1.0, 0.0, -8.0, 5.0, 3.0}), 1e-12);
}

TEST(solve_with_one_right_hand_side) {
    const Matrix A = Matrix::of(2, 2, {4.0, 2.0, 2.0, 3.0});
    expect_matrix(solve_spd(A, Matrix::of(2, 1, {10.0, 8.0})), Matrix::of(2, 1, {1.75, 1.5}), 1e-12);
    CHECK_NEAR(logdet_spd(A), std::log(8.0), 1e-12);
}

TEST(scalar_predict_and_update) {
    const KalmanModel m = random_walk(0.5, 1.0);
    KalmanState s;
    s.x = Matrix::of(1, 1, {0.0});
    s.P = Matrix::of(1, 1, {0.5});
    const KalmanState p = kalman_predict(m, s);
    CHECK_NEAR(p.x.a[0], 0.0, 1e-12);
    CHECK_NEAR(p.P.a[0], 1.0, 1e-12);
    const KalmanUpdate u = kalman_update(m, p, Matrix::of(1, 1, {2.0}));
    CHECK_NEAR(u.S.a[0], 2.0, 1e-12);
    CHECK_NEAR(u.innovation.a[0], 2.0, 1e-12);
    CHECK_NEAR(u.state.x.a[0], 1.0, 1e-12);
    CHECK_NEAR(u.state.P.a[0], 0.5, 1e-12);
    CHECK_NEAR(u.log_likelihood, -0.5 * (kLog2Pi + std::log(2.0) + 2.0), 1e-12);
}

TEST(predicted_covariance_of_constant_velocity) {
    KalmanModel m = constant_velocity(1.0, 0.0, 1.0);
    KalmanState s;
    s.x = Matrix::of(2, 1, {1.0, 2.0});
    s.P = identity(2);
    const KalmanState p = kalman_predict(m, s);
    expect_matrix(p.x, Matrix::of(2, 1, {3.0, 2.0}), 1e-12);
    expect_matrix(p.P, Matrix::of(2, 2, {2.0, 1.0, 1.0, 1.0}), 1e-12);
}

TEST(update_moves_towards_the_measurement) {
    const KalmanModel m = constant_velocity(1.0, 0.0, 1.0);
    KalmanState p;
    p.x = Matrix::of(2, 1, {0.0, 0.0});
    p.P = Matrix::of(2, 2, {2.0, 1.0, 1.0, 1.0});
    const KalmanUpdate u = kalman_update(m, p, Matrix::of(1, 1, {3.0}));
    CHECK_NEAR(u.S.a[0], 3.0, 1e-12);
    CHECK_NEAR(u.innovation.a[0], 3.0, 1e-12);
    expect_matrix(u.state.x, Matrix::of(2, 1, {2.0, 1.0}), 1e-12);
    expect_matrix(u.state.P, Matrix::of(2, 2, {2.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0, 2.0 / 3.0}), 1e-12);
    CHECK_NEAR(u.log_likelihood, -0.5 * (kLog2Pi + std::log(3.0) + 3.0), 1e-12);
}

TEST(filter_over_two_measurements) {
    const KalmanModel m = random_walk(0.5, 1.0);
    KalmanState s;
    s.x = Matrix::of(1, 1, {0.0});
    s.P = Matrix::of(1, 1, {0.5});
    const KalmanRun run = kalman_filter(m, s, {Matrix::of(1, 1, {2.0}), Matrix::of(1, 1, {1.0})});
    CHECK_EQ(run.predicted.size(), std::size_t(2));
    CHECK_EQ(run.filtered.size(), std::size_t(2));
    CHECK_EQ(run.used, std::size_t(2));
    CHECK_NEAR(run.filtered[0].x.a[0], 1.0, 1e-12);
    // Second step: P = 0.5 + 0.5 = 1 again, S = 2, innovation 0.
    CHECK_NEAR(run.predicted[1].P.a[0], 1.0, 1e-12);
    CHECK_NEAR(run.filtered[1].x.a[0], 1.0, 1e-12);
    CHECK_NEAR(run.filtered[1].P.a[0], 0.5, 1e-12);
    CHECK_NEAR(run.log_likelihood, -0.5 * (kLog2Pi + std::log(2.0) + 2.0) - 0.5 * (kLog2Pi + std::log(2.0)), 1e-12);
}

TEST(constant_velocity_model_with_unit_step) {
    const KalmanModel m = constant_velocity(1.0, 3.0, 0.25);
    expect_matrix(m.F, Matrix::of(2, 2, {1.0, 1.0, 0.0, 1.0}), 0.0);
    expect_matrix(m.Q, Matrix::of(2, 2, {1.0, 1.5, 1.5, 3.0}), 1e-12);
    expect_matrix(m.H, Matrix::of(1, 2, {1.0, 0.0}), 0.0);
    expect_matrix(m.R, Matrix::of(1, 1, {0.25}), 0.0);
}

TEST(planar_model_layout) {
    const KalmanModel m = constant_velocity_2d(1.0, 3.0, 0.25);
    CHECK_EQ(m.F.rows, std::size_t(4));
    CHECK_EQ(m.H.rows, std::size_t(2));
    CHECK_EQ(m.H.cols, std::size_t(4));
    CHECK_NEAR(m.F.at(2, 3), 1.0, 0.0);
    CHECK_NEAR(m.F.at(0, 2), 0.0, 0.0);
    CHECK_NEAR(m.H.at(1, 2), 1.0, 0.0);
    CHECK_NEAR(m.H.at(1, 0), 0.0, 0.0);
    CHECK_NEAR(m.Q.at(3, 3), 3.0, 1e-12);
    CHECK_NEAR(m.R.at(1, 1), 0.25, 0.0);
    CHECK_NEAR(m.R.at(0, 1), 0.0, 0.0);
}

TEST(rejects_mismatched_shapes) {
    const KalmanModel m = constant_velocity(1.0, 1.0, 1.0);
    KalmanState s;
    s.x = Matrix::of(2, 1, {0.0, 0.0});
    s.P = identity(2);
    int n = 0;
    try {
        kalman_update(m, s, Matrix::of(2, 1, {1.0, 2.0}));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        KalmanState bad = s;
        bad.P = identity(3);
        kalman_predict(m, bad);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        cholesky(Matrix(2, 3));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        constant_velocity(0.0, 1.0, 1.0);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 4);
}

TEST_MAIN

