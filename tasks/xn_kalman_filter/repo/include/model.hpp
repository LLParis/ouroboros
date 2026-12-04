#pragma once
#include "kalman.hpp"

// Ready-made models.

// A scalar random walk observed directly: n = k = 1, F = [1], Q = [q],
// H = [1], R = [r].
// Throws std::invalid_argument unless q >= 0 and r > 0, both finite.
KalmanModel random_walk(double q, double r);

// Motion along a line with nearly constant velocity, sampled every dt
// seconds, of which the position is measured. The state is (position,
// velocity):
//
//   F = | 1  dt |     Q = q * | dt^3 / 3   dt^2 / 2 |     H = | 1  0 |     R = | r |
//       | 0   1 |             | dt^2 / 2   dt       |
//
// (Q is the covariance that white acceleration noise of intensity q
// accumulates over one step.)
// Throws std::invalid_argument unless dt > 0, q >= 0 and r > 0, all finite.
KalmanModel constant_velocity(double dt, double q, double r);

// Two independent copies of constant_velocity(dt, q, r), one per axis of a
// plane. The state is (x, vx, y, vy) and the measurement is (x, y): F, Q, H
// and R are block diagonal with the 1-D matrices as blocks.
KalmanModel constant_velocity_2d(double dt, double q, double r);

