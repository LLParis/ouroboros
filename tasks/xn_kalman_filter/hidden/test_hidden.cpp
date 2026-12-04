#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include "cholesky.hpp"
#include "kalman.hpp"
#include "mini_test.hpp"
#include "model.hpp"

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

static void expect_matrix(const Matrix& got, const Matrix& want, double eps) {
    CHECK_EQ(got.rows, want.rows);
    CHECK_EQ(got.cols, want.cols);
    for (std::size_t e = 0; e < want.a.size(); ++e) CHECK_NEAR(got.a[e], want.a[e], eps);
}

static void expect_exactly_symmetric(const Matrix& P) {
    CHECK_EQ(P.rows, P.cols);
    for (std::size_t i = 0; i < P.rows; ++i)
        for (std::size_t j = 0; j < i; ++j) CHECK(P.at(i, j) == P.at(j, i));
}

// Fixed scrambled values in [-1, 1).
static Matrix scrambled(std::size_t r, std::size_t c, std::uint64_t seed) {
    Matrix m(r, c);
    std::uint64_t s = seed * 2654435761ULL + 31337;
    for (double& v : m.a) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        v = double((s >> 33) % 2000) / 1000.0 - 1.0;
    }
    return m;
}

// M * transpose(M) + shift * I: symmetric positive definite.
static Matrix spd(std::size_t n, std::uint64_t seed, double shift) {
    const Matrix M = scrambled(n, n, seed);
    Matrix A = mat_mul(M, transposed(M));
    for (std::size_t i = 0; i < n; ++i) A.at(i, i) += shift;
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < i; ++j) A.at(i, j) = A.at(j, i);
    return A;
}

// Inverse and log-determinant by Gauss-Jordan elimination in extended precision.
static Matrix inverse(const Matrix& A, long double* logdet = nullptr) {
    const std::size_t n = A.rows;
    std::vector<std::vector<long double>> w(n, std::vector<long double>(2 * n, 0.0L));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) w[i][j] = A.at(i, j);
        w[i][n + i] = 1.0L;
    }
    long double ld = 0.0L;
    for (std::size_t k = 0; k < n; ++k) {
        std::size_t p = k;
        for (std::size_t r = k + 1; r < n; ++r)
            if (std::fabs(w[r][k]) > std::fabs(w[p][k])) p = r;
        std::swap(w[k], w[p]);
        ld += std::log(std::fabs(w[k][k]));
        const long double d = w[k][k];
        for (std::size_t c = 0; c < 2 * n; ++c) w[k][c] /= d;
        for (std::size_t r = 0; r < n; ++r) {
            if (r == k) continue;
            const long double f = w[r][k];
            for (std::size_t c = 0; c < 2 * n; ++c) w[r][c] -= f * w[k][c];
        }
    }
    if (logdet) *logdet = ld;
    Matrix out(n, n);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) out.at(i, j) = static_cast<double>(w[i][n + j]);
    return out;
}

struct Problem {
    KalmanModel m;
    KalmanState s;
    Matrix z;
};

// n = 3 states, k = 2 sensors with correlated noise.
static Problem sample_problem() {
    Problem p;
    p.m.F = scrambled(3, 3, 1);
    p.m.Q = spd(3, 2, 0.1);
    p.m.H = scrambled(2, 3, 3);
    p.m.R = Matrix::of(2, 2, {0.8, 0.5, 0.5, 0.6});
    p.s.x = scrambled(3, 1, 4);
    p.s.P = spd(3, 5, 0.5);
    p.z = Matrix::of(2, 1, {0.7, -1.1});
    return p;
}

TEST(cholesky_factor_reproduces_the_matrix) {
    for (std::size_t n : {1u, 2u, 4u, 7u}) {
        const Matrix A = spd(n, 10 + n, 0.25);
        const Matrix L = cholesky(A);
        for (std::size_t i = 0; i < n; ++i) {
            CHECK(L.at(i, i) > 0.0);
            for (std::size_t j = i + 1; j < n; ++j) CHECK_EQ(L.at(i, j), 0.0);
        }
        expect_matrix(mat_mul(L, transposed(L)), A, 1e-12);
    }
}

TEST(indefinite_and_malformed_matrices_are_rejected) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    int domain = 0;
    domain += throws<std::domain_error>([] { cholesky(Matrix::of(2, 2, {1.0, 2.0, 2.0, 1.0})); });
    domain += throws<std::domain_error>([] { cholesky(Matrix(3, 3)); });
    domain += throws<std::domain_error>([] { cholesky(Matrix::of(1, 1, {-4.0})); });
    domain += throws<std::domain_error>([] { cholesky(Matrix::of(2, 2, {1.0, 1.0, 1.0, 1.0})); });
    domain += throws<std::domain_error>([&] { cholesky(Matrix::of(2, 2, {nan, 0.0, 0.0, 1.0})); });
    domain += throws<std::domain_error>([] { solve_spd(Matrix::of(2, 2, {1.0, 2.0, 2.0, 1.0}), Matrix(2, 1)); });
    domain += throws<std::domain_error>([] { logdet_spd(Matrix::of(2, 2, {0.0, 0.0, 0.0, 1.0})); });
    domain += throws<std::domain_error>([] { logdet_spd(Matrix::of(2, 2, {-1.0, 0.0, 0.0, -1.0})); });
    CHECK_EQ(domain, 8);
    int invalid = 0;
    invalid += throws<std::invalid_argument>([] { cholesky(Matrix()); });
    invalid += throws<std::invalid_argument>([] { cholesky(Matrix(2, 3)); });
    invalid += throws<std::invalid_argument>([] { cholesky(Matrix::of(2, 2, {2.0, 0.5, 0.6, 2.0})); });
    invalid += throws<std::invalid_argument>([] { solve_spd(identity(2), Matrix(3, 1)); });
    invalid += throws<std::invalid_argument>([] { logdet_spd(Matrix(1, 2)); });
    CHECK_EQ(invalid, 5);
    // Symmetric to within the stated tolerance is accepted.
    const Matrix L = cholesky(Matrix::of(2, 2, {2.0, 0.5, 0.5 + 1e-12, 2.0}));
    CHECK_NEAR(L.at(1, 0), 0.5 / std::sqrt(2.0), 1e-9);
}

TEST(solve_with_several_right_hand_sides) {
    const Matrix A = spd(5, 21, 0.5);
    const Matrix B = scrambled(5, 3, 22);
    const Matrix X = solve_spd(A, B);
    CHECK_EQ(X.rows, std::size_t(5));
    CHECK_EQ(X.cols, std::size_t(3));
    expect_matrix(mat_mul(A, X), B, 1e-11);
    expect_matrix(solve_spd(A, A), identity(5), 1e-10);
    const Matrix wide = solve_spd(Matrix::of(1, 1, {4.0}), Matrix::of(1, 4, {4.0, 8.0, -2.0, 0.0}));
    expect_matrix(wide, Matrix::of(1, 4, {1.0, 2.0, -0.5, 0.0}), 1e-12);
}

TEST(log_determinant_at_extreme_scales) {
    const double ln10 = std::log(10.0);
    Matrix big(3, 3);
    big.at(0, 0) = 1e200;
    big.at(1, 1) = 1e200;
    big.at(2, 2) = 1e150;
    CHECK_NEAR(logdet_spd(big) / (550.0 * ln10), 1.0, 1e-9);
    Matrix tiny(4, 4);
    for (std::size_t i = 0; i < 4; ++i) tiny.at(i, i) = 1e-200;
    CHECK_NEAR(logdet_spd(tiny) / (-800.0 * ln10), 1.0, 1e-9);
    const Matrix A = spd(6, 30, 0.3);
    long double want = 0.0L;
    inverse(A, &want);
    CHECK_NEAR(logdet_spd(A), static_cast<double>(want), 1e-10);
    Matrix scaled = A;
    for (double& v : scaled.a) v *= 1e80;
    CHECK_NEAR(logdet_spd(scaled), static_cast<double>(want) + 6.0 * 80.0 * ln10, 1e-7);
}

TEST(update_is_the_conditional_distribution) {
    const Problem p = sample_problem();
    const KalmanUpdate u = kalman_update(p.m, p.s, p.z);
    // Information form: P+ = (P^-1 + H^T R^-1 H)^-1, x+ = P+ (P^-1 x + H^T R^-1 z).
    const Matrix Pi = inverse(p.s.P), Ri = inverse(p.m.R), Ht = transposed(p.m.H);
    const Matrix want_P = inverse(mat_add(Pi, mat_mul(mat_mul(Ht, Ri), p.m.H)));
    const Matrix want_x = mat_mul(want_P, mat_add(mat_mul(Pi, p.s.x), mat_mul(mat_mul(Ht, Ri), p.z)));
    expect_matrix(u.state.P, want_P, 1e-10);
    expect_matrix(u.state.x, want_x, 1e-10);
    expect_matrix(u.innovation, mat_sub(p.z, mat_mul(p.m.H, p.s.x)), 1e-12);
    expect_matrix(u.S, mat_add(mat_mul(mat_mul(p.m.H, p.s.P), Ht), p.m.R), 1e-12);
    expect_exactly_symmetric(u.state.P);
    expect_exactly_symmetric(u.S);
}

TEST(log_likelihood_with_correlated_sensors) {
    const Problem p = sample_problem();
    const KalmanUpdate u = kalman_update(p.m, p.s, p.z);
    const Matrix S = mat_add(mat_mul(mat_mul(p.m.H, p.s.P), transposed(p.m.H)), p.m.R);
    const Matrix nu = mat_sub(p.z, mat_mul(p.m.H, p.s.x));
    const double det = S.at(0, 0) * S.at(1, 1) - S.at(0, 1) * S.at(1, 0);
    const double quad = (S.at(1, 1) * nu.a[0] * nu.a[0] - 2.0 * S.at(0, 1) * nu.a[0] * nu.a[1] + S.at(0, 0) * nu.a[1] * nu.a[1]) / det;
    const double two_pi = 2.0 * std::acos(-1.0);
    CHECK_NEAR(u.log_likelihood, -0.5 * (2.0 * std::log(two_pi) + std::log(det) + quad), 1e-10);
    // A hand-sized case: prior N(0, I), H = I, R = [[1, 1], [1, 2]], z = (2, 0).
    KalmanModel m;
    m.F = identity(2);
    m.Q = Matrix(2, 2);
    m.H = identity(2);
    m.R = Matrix::of(2, 2, {1.0, 1.0, 1.0, 2.0});
    KalmanState s;
    s.x = Matrix(2, 1);
    s.P = identity(2);
    const KalmanUpdate v = kalman_update(m, s, Matrix::of(2, 1, {2.0, 0.0}));
    // S = [[2, 1], [1, 3]], det 5, z^T S^-1 z = 12 / 5.
    CHECK_NEAR(v.log_likelihood, -0.5 * (2.0 * std::log(two_pi) + std::log(5.0) + 2.4), 1e-12);
    expect_matrix(v.state.x, Matrix::of(2, 1, {1.2, -0.4}), 1e-12);
}

TEST(update_stays_accurate_with_a_vague_prior) {
    const KalmanModel m = random_walk(0.0, 1e-6);
    KalmanState s;
    s.x = Matrix::of(1, 1, {0.0});
    s.P = Matrix::of(1, 1, {1e12});
    const KalmanUpdate u = kalman_update(m, s, Matrix::of(1, 1, {1.0}));
    CHECK(u.state.P.a[0] > 0.0);
    CHECK_NEAR(u.state.P.a[0] / 1e-6, 1.0, 1e-6);
    CHECK_NEAR(u.state.x.a[0], 1.0, 1e-9);
    // Two states, only the first is measured (precisely); the second keeps its variance.
    KalmanModel c;
    c.F = identity(2);
    c.Q = Matrix(2, 2);
    c.H = Matrix::of(1, 2, {1.0, 0.0});
    c.R = Matrix::of(1, 1, {1e-8});
    KalmanState t;
    t.x = Matrix(2, 1);
    t.P = Matrix::of(2, 2, {1e10, 0.0, 0.0, 4.0});
    const KalmanUpdate v = kalman_update(c, t, Matrix::of(1, 1, {5.0}));
    CHECK_NEAR(v.state.P.at(0, 0) / 1e-8, 1.0, 1e-6);
    CHECK_NEAR(v.state.P.at(1, 1), 4.0, 1e-9);
    CHECK_NEAR(v.state.x.a[0], 5.0, 1e-9);
    expect_exactly_symmetric(v.state.P);
}

TEST(prediction_matches_the_definition) {
    const Problem p = sample_problem();
    const KalmanState next = kalman_predict(p.m, p.s);
    expect_matrix(next.x, mat_mul(p.m.F, p.s.x), 1e-12);
    expect_matrix(next.P, mat_add(mat_mul(mat_mul(p.m.F, p.s.P), transposed(p.m.F)), p.m.Q), 1e-12);
    expect_exactly_symmetric(next.P);
    // Repeated prediction keeps exact symmetry.
    KalmanState s = p.s;
    for (int i = 0; i < 25; ++i) {
        s = kalman_predict(p.m, s);
        expect_exactly_symmetric(s.P);
    }
    for (int i = 0; i < 10; ++i) {
        s = kalman_update(p.m, kalman_predict(p.m, s), p.z).state;
        expect_exactly_symmetric(s.P);
        for (std::size_t d = 0; d < 3; ++d) CHECK(s.P.at(d, d) > 0.0);
    }
}

TEST(filter_lets_time_pass_without_a_measurement) {
    const KalmanModel m = random_walk(0.5, 1.0);
    KalmanState s;
    s.x = Matrix::of(1, 1, {0.0});
    s.P = Matrix::of(1, 1, {0.5});
    const KalmanRun run = kalman_filter(m, s, {std::nullopt, std::nullopt, Matrix::of(1, 1, {4.0}), std::nullopt});
    CHECK_EQ(run.predicted.size(), std::size_t(4));
    CHECK_EQ(run.filtered.size(), std::size_t(4));
    CHECK_EQ(run.used, std::size_t(1));
    CHECK_NEAR(run.predicted[0].P.a[0], 1.0, 1e-12);
    CHECK_NEAR(run.filtered[0].P.a[0], 1.0, 1e-12);
    CHECK_NEAR(run.filtered[1].P.a[0], 1.5, 1e-12);
    CHECK_NEAR(run.predicted[2].P.a[0], 2.0, 1e-12);
    // S = 3, gain 2/3.
    CHECK_NEAR(run.filtered[2].x.a[0], 8.0 / 3.0, 1e-12);
    CHECK_NEAR(run.filtered[2].P.a[0], 2.0 / 3.0, 1e-12);
    CHECK_NEAR(run.filtered[3].P.a[0], 2.0 / 3.0 + 0.5, 1e-12);
    CHECK_NEAR(run.filtered[3].x.a[0], 8.0 / 3.0, 1e-12);
    const double two_pi = 2.0 * std::acos(-1.0);
    CHECK_NEAR(run.log_likelihood, -0.5 * (std::log(two_pi) + std::log(3.0) + 16.0 / 3.0), 1e-12);
    const KalmanRun none = kalman_filter(m, s, {});
    CHECK(none.predicted.empty());
    CHECK_EQ(none.log_likelihood, 0.0);
    const KalmanRun gaps = kalman_filter(m, s, {std::nullopt, std::nullopt});
    CHECK_EQ(gaps.used, std::size_t(0));
    CHECK_EQ(gaps.log_likelihood, 0.0);
    CHECK_NEAR(gaps.filtered[1].P.a[0], 1.5, 1e-12);
}

TEST(filter_is_predict_then_update_at_every_step) {
    const Problem p = sample_problem();
    std::vector<std::optional<Matrix>> zs;
    for (int i = 0; i < 6; ++i) {
        if (i == 2 || i == 3) {
            zs.push_back(std::nullopt);
        } else {
            zs.push_back(scrambled(2, 1, 50 + i));
        }
    }
    const KalmanRun run = kalman_filter(p.m, p.s, zs);
    KalmanState s = p.s;
    double total = 0.0;
    for (std::size_t i = 0; i < zs.size(); ++i) {
        s = kalman_predict(p.m, s);
        expect_matrix(run.predicted[i].x, s.x, 1e-12);
        expect_matrix(run.predicted[i].P, s.P, 1e-12);
        if (zs[i].has_value()) {
            const KalmanUpdate u = kalman_update(p.m, s, *zs[i]);
            s = u.state;
            total += u.log_likelihood;
        }
        expect_matrix(run.filtered[i].x, s.x, 1e-12);
        expect_matrix(run.filtered[i].P, s.P, 1e-12);
    }
    CHECK_EQ(run.used, std::size_t(4));
    CHECK_NEAR(run.log_likelihood, total, 1e-10);
}

TEST(constant_velocity_with_other_time_steps) {
    const KalmanModel m = constant_velocity(0.5, 2.0, 0.1);
    expect_matrix(m.F, Matrix::of(2, 2, {1.0, 0.5, 0.0, 1.0}), 0.0);
    expect_matrix(m.Q, Matrix::of(2, 2, {2.0 * 0.125 / 3.0, 0.25, 0.25, 1.0}), 1e-15);
    const KalmanModel w = constant_velocity(3.0, 1.0, 2.0);
    expect_matrix(w.Q, Matrix::of(2, 2, {9.0, 4.5, 4.5, 3.0}), 1e-12);
    const KalmanModel plane = constant_velocity_2d(2.0, 3.0, 0.5);
    const Matrix want_Q = Matrix::of(4, 4, {8.0, 6.0, 0.0, 0.0, 6.0, 6.0, 0.0, 0.0, 0.0, 0.0, 8.0, 6.0, 0.0, 0.0, 6.0, 6.0});
    expect_matrix(plane.Q, want_Q, 1e-12);
    expect_matrix(plane.F, Matrix::of(4, 4, {1.0, 2.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 1.0}), 0.0);
    expect_matrix(plane.H, Matrix::of(2, 4, {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0}), 0.0);
    expect_matrix(plane.R, Matrix::of(2, 2, {0.5, 0.0, 0.0, 0.5}), 0.0);
}

TEST(tracking_a_straight_line_in_the_plane) {
    // Noise-free measurements of a point moving with velocity (2, -1).
    const KalmanModel m = constant_velocity_2d(0.5, 0.01, 0.04);
    KalmanState s;
    s.x = Matrix(4, 1);
    s.P = identity(4);
    for (std::size_t i = 0; i < 4; ++i) s.P.at(i, i) = 100.0;
    std::vector<std::optional<Matrix>> zs;
    for (int t = 1; t <= 40; ++t) {
        if (t % 7 == 0) {
            zs.push_back(std::nullopt);
        } else {
            zs.push_back(Matrix::of(2, 1, {1.0 + 2.0 * 0.5 * t, 3.0 - 1.0 * 0.5 * t}));
        }
    }
    const KalmanRun run = kalman_filter(m, s, zs);
    const KalmanState& last = run.filtered.back();
    CHECK_NEAR(last.x.a[0], 1.0 + 2.0 * 20.0, 0.05);
    CHECK_NEAR(last.x.a[1], 2.0, 0.05);
    CHECK_NEAR(last.x.a[2], 3.0 - 20.0, 0.05);
    CHECK_NEAR(last.x.a[3], -1.0, 0.05);
    CHECK_EQ(run.used, std::size_t(35));
    expect_exactly_symmetric(last.P);
    // The two axes never mix.
    CHECK_NEAR(last.P.at(0, 2), 0.0, 1e-12);
    CHECK_NEAR(last.P.at(1, 3), 0.0, 1e-12);
    CHECK(last.P.at(0, 0) > 0.0 && last.P.at(0, 0) < 0.04);
}

TEST(rejects_bad_arguments) {
    const Problem p = sample_problem();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += throws<std::invalid_argument>([&] { kalman_update(p.m, p.s, Matrix(3, 1)); });
    n += throws<std::invalid_argument>([&] { kalman_update(p.m, p.s, Matrix(1, 2)); });
    {
        Problem q = p;
        q.m.H = scrambled(2, 2, 1);
        n += throws<std::invalid_argument>([&] { kalman_update(q.m, q.s, q.z); });
        n += throws<std::invalid_argument>([&] { kalman_predict(q.m, q.s); });
        q = p;
        q.m.R = identity(3);
        n += throws<std::invalid_argument>([&] { kalman_update(q.m, q.s, q.z); });
        q = p;
        q.m.Q = identity(2);
        n += throws<std::invalid_argument>([&] { kalman_predict(q.m, q.s); });
        q = p;
        q.s.x = Matrix(1, 3);
        n += throws<std::invalid_argument>([&] { kalman_predict(q.m, q.s); });
        q = p;
        q.s.x = Matrix();
        q.s.P = Matrix();
        n += throws<std::invalid_argument>([&] { kalman_filter(q.m, q.s, {}); });
    }
    n += throws<std::invalid_argument>([] { random_walk(-1.0, 1.0); });
    n += throws<std::invalid_argument>([] { random_walk(1.0, 0.0); });
    n += throws<std::invalid_argument>([&] { random_walk(inf, 1.0); });
    n += throws<std::invalid_argument>([] { constant_velocity(-1.0, 1.0, 1.0); });
    n += throws<std::invalid_argument>([&] { constant_velocity(inf, 1.0, 1.0); });
    n += throws<std::invalid_argument>([] { constant_velocity_2d(1.0, 1.0, -2.0); });
    CHECK_EQ(n, 14);
    // An indefinite R surfaces as a domain error from the factorization.
    Problem bad = p;
    bad.m.R = Matrix::of(2, 2, {-1.0, 0.0, 0.0, -1.0});
    bad.s.P = Matrix(3, 3);
    CHECK_EQ(throws<std::domain_error>([&] { kalman_update(bad.m, bad.s, bad.z); }), 1);
}

TEST_MAIN

