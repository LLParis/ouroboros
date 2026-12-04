#include "kalman.hpp"

#include <cmath>

#include "cholesky.hpp"

namespace {

Matrix symmetrized(const Matrix& M) {
    Matrix out = M;
    for (std::size_t i = 0; i < M.rows; ++i)
        for (std::size_t j = 0; j < i; ++j) {
            const double mean = 0.5 * (M.at(i, j) + M.at(j, i));
            out.at(i, j) = mean;
            out.at(j, i) = mean;
        }
    return out;
}

void check_shapes(const KalmanModel& m, const KalmanState& s) {
    const std::size_t n = s.x.rows;
    const std::size_t k = m.H.rows;
    if (n == 0 || s.x.cols != 1) throw std::invalid_argument("kalman: the state mean must be an n x 1 column");
    if (s.P.rows != n || s.P.cols != n) throw std::invalid_argument("kalman: P must be n x n");
    if (m.F.rows != n || m.F.cols != n) throw std::invalid_argument("kalman: F must be n x n");
    if (m.Q.rows != n || m.Q.cols != n) throw std::invalid_argument("kalman: Q must be n x n");
    if (k == 0 || m.H.cols != n) throw std::invalid_argument("kalman: H must be k x n");
    if (m.R.rows != k || m.R.cols != k) throw std::invalid_argument("kalman: R must be k x k");
}

}  // namespace

KalmanState kalman_predict(const KalmanModel& model, const KalmanState& state) {
    check_shapes(model, state);
    KalmanState next;
    next.x = mat_mul(model.F, state.x);
    next.P = symmetrized(mat_add(mat_mul(mat_mul(model.F, state.P), transposed(model.F)), model.Q));
    return next;
}

KalmanUpdate kalman_update(const KalmanModel& model, const KalmanState& predicted, const Matrix& z) {
    check_shapes(model, predicted);
    const std::size_t n = predicted.x.rows;
    const std::size_t k = model.H.rows;
    if (z.rows != k || z.cols != 1) throw std::invalid_argument("kalman: the measurement must be a k x 1 column");

    KalmanUpdate out;
    const Matrix PHt = mat_mul(predicted.P, transposed(model.H));
    out.S = symmetrized(mat_add(mat_mul(model.H, PHt), model.R));
    out.innovation = mat_sub(z, mat_mul(model.H, predicted.x));
    // Gain K = P H^T S^-1, computed from S K^T = H P.
    const Matrix K = transposed(solve_spd(out.S, transposed(PHt)));
    out.state.x = mat_add(predicted.x, mat_mul(K, out.innovation));
    const Matrix A = mat_sub(identity(n), mat_mul(K, model.H));
    // A P A^T + K R K^T keeps the result positive when A nearly vanishes.
    const Matrix APAt = mat_mul(mat_mul(A, predicted.P), transposed(A));
    const Matrix KRKt = mat_mul(mat_mul(K, model.R), transposed(K));
    out.state.P = symmetrized(mat_add(APAt, KRKt));

    double distance = 0.0;
    const Matrix weighted = solve_spd(out.S, out.innovation);
    for (std::size_t i = 0; i < k; ++i) distance += out.innovation.at(i, 0) * weighted.at(i, 0);
    const double two_pi = 2.0 * std::acos(-1.0);
    out.log_likelihood = -0.5 * (static_cast<double>(k) * std::log(two_pi) + logdet_spd(out.S) + distance);
    return out;
}

KalmanRun kalman_filter(const KalmanModel& model, const KalmanState& initial,
                        const std::vector<std::optional<Matrix>>& measurements) {
    check_shapes(model, initial);
    KalmanRun run;
    KalmanState current = initial;
    for (const std::optional<Matrix>& z : measurements) {
        current = kalman_predict(model, current);
        run.predicted.push_back(current);
        if (!z.has_value()) {
            run.filtered.push_back(current);
            continue;
        }
        const KalmanUpdate update = kalman_update(model, current, *z);
        current = update.state;
        run.filtered.push_back(current);
        run.log_likelihood += update.log_likelihood;
        ++run.used;
    }
    return run;
}

