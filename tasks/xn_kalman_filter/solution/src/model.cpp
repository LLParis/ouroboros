#include "model.hpp"

#include <cmath>

namespace {

void check_noise(double q, double r) {
    if (!std::isfinite(q) || !std::isfinite(r) || q < 0.0 || !(r > 0.0))
        throw std::invalid_argument("model: need finite q >= 0 and r > 0");
}

// Copies `block` into `target` with its top-left corner at (row, col).
void place(Matrix& target, const Matrix& block, std::size_t row, std::size_t col) {
    for (std::size_t i = 0; i < block.rows; ++i)
        for (std::size_t j = 0; j < block.cols; ++j) target.at(row + i, col + j) = block.at(i, j);
}

}  // namespace

KalmanModel random_walk(double q, double r) {
    check_noise(q, r);
    KalmanModel m;
    m.F = Matrix::of(1, 1, {1.0});
    m.Q = Matrix::of(1, 1, {q});
    m.H = Matrix::of(1, 1, {1.0});
    m.R = Matrix::of(1, 1, {r});
    return m;
}

KalmanModel constant_velocity(double dt, double q, double r) {
    check_noise(q, r);
    if (!std::isfinite(dt) || !(dt > 0.0)) throw std::invalid_argument("model: need a finite dt > 0");
    KalmanModel m;
    m.F = Matrix::of(2, 2, {1.0, dt, 0.0, 1.0});
    m.Q = Matrix::of(2, 2, {q * dt * dt * dt / 3.0, q * dt * dt / 2.0, q * dt * dt / 2.0, q * dt});
    m.H = Matrix::of(1, 2, {1.0, 0.0});
    m.R = Matrix::of(1, 1, {r});
    return m;
}

KalmanModel constant_velocity_2d(double dt, double q, double r) {
    const KalmanModel axis = constant_velocity(dt, q, r);
    KalmanModel m;
    m.F = Matrix(4, 4);
    m.Q = Matrix(4, 4);
    m.H = Matrix(2, 4);
    m.R = Matrix(2, 2);
    for (std::size_t b = 0; b < 2; ++b) {
        place(m.F, axis.F, 2 * b, 2 * b);
        place(m.Q, axis.Q, 2 * b, 2 * b);
        place(m.H, axis.H, b, 2 * b);
        place(m.R, axis.R, b, b);
    }
    return m;
}
