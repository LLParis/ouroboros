#pragma once
#include <cstddef>
#include <optional>
#include <vector>

#include "smallmat.hpp"

// A linear Gaussian state-space model with an n-dimensional state and
// k-dimensional measurements:
//
//   state:        x[t] = F x[t-1] + w,   w ~ N(0, Q)
//   measurement:  z[t] = H x[t]   + v,   v ~ N(0, R)
//
// with all noises independent of each other and of the past.
struct KalmanModel {
    Matrix F;  // n x n
    Matrix Q;  // n x n, symmetric positive semidefinite
    Matrix H;  // k x n
    Matrix R;  // k x k, symmetric positive definite
};

// A Gaussian belief about the state: mean x (n x 1) and covariance P (n x n).
struct KalmanState {
    Matrix x;
    Matrix P;
};

// Requirements shared by kalman_predict and kalman_update:
//   - The returned covariance is EXACTLY symmetric: P(i, j) == P(j, i) holds
//     bit for bit, whatever the inputs.
//   - Every function throws std::invalid_argument when the shapes of the
//     model, the state and the measurement do not fit together as described
//     above (n >= 1, k >= 1).

// The belief about x[t] given a belief about x[t-1]: the mean and covariance
// of F x + w for x distributed as `state`.
KalmanState kalman_predict(const KalmanModel& model, const KalmanState& state);

struct KalmanUpdate {
    KalmanState state;      // the belief after seeing z
    Matrix innovation;      // z - H x, k x 1, with x the mean before the update
    Matrix S;               // covariance of the innovation, k x k
    double log_likelihood;  // see below
};

// Conditions the belief `predicted` about x[t] on the measurement z (k x 1).
//
//   - `state` is the exact conditional distribution of the state given z:
//     its mean and its covariance.
//   - `innovation` is z minus the measurement expected before the update,
//     and S is the covariance of that difference under the model.
//   - `log_likelihood` is the natural logarithm of the probability density
//     of z under the belief before the update, i.e. of the k-dimensional
//     Gaussian density with mean H x and covariance S, evaluated at z. S is
//     in general not diagonal.
//
// Accuracy: for well-scaled problems every entry must be within 1e-9 of the
// exact value. In addition the returned covariance must stay accurate when
// the prior is far less certain than the measurement: for n = k = 1, H = 1,
// P = 1e12 and R = 1e-6 the exact posterior variance is P R / (P + R), about
// 1e-6, and the result must be within a relative error of 1e-6 of it (not
// 0, not negative).
KalmanUpdate kalman_update(const KalmanModel& model, const KalmanState& predicted, const Matrix& z);

struct KalmanRun {
    std::vector<KalmanState> predicted;  // belief about x[t] before measurement t
    std::vector<KalmanState> filtered;   // belief about x[t] after measurement t
    double log_likelihood = 0.0;         // sum over the steps that had a measurement
    std::size_t used = 0;                // number of steps that had a measurement
};

// Runs the filter over a sequence of measurements. `initial` is the belief
// about x[0]; measurements[i] belongs to time t = i + 1, so one prediction
// step precedes every measurement, the first one included. A missing
// measurement (std::nullopt) means that time passes without an observation:
// the state still evolves over that step, and the filtered belief for that
// step is the predicted one. `predicted` and `filtered` have one entry per
// element of `measurements`.
KalmanRun kalman_filter(const KalmanModel& model, const KalmanState& initial,
                        const std::vector<std::optional<Matrix>>& measurements);

