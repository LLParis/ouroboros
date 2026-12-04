#pragma once
#include "ode_types.hpp"

struct Tolerances {
    double rtol = 1e-6;
    double atol = 1e-9;
};

// The scaled error of one attempt: the root MEAN square, over the
// components i, of  error[i] / (atol + rtol * m_i),  where m_i is the larger
// of |y_old[i]| and |y_new[i]|. An attempt is acceptable when this is <= 1.
// An empty state has norm 0. Throws std::invalid_argument if the sizes
// differ, a tolerance is negative, or both tolerances are 0.
double error_norm(const State& error, const State& y_old, const State& y_new, const Tolerances& tol);

struct StepPolicy {
    double safety = 0.9;
    double min_factor = 0.2;
    double max_factor = 5.0;
};

struct Decision {
    bool accept;
    double factor;  // the next attempt uses the step just tried times this
};

// Decides about an attempt from its scaled error.
//   * accept exactly when norm <= 1.
//   * The proposed factor is safety * norm^(-1/3), limited to
//     [min_factor, max_factor]; a norm of 0 therefore gives max_factor.
//   * A step never grows right after trouble: the factor is at most 1 for a
//     rejected attempt, and also for the attempt that directly follows a
//     rejected one (after_rejection == true), whatever its own error.
//   * A norm that is not finite (NaN or infinity) is a rejection with factor
//     min_factor.
// Throws std::invalid_argument if norm is negative.
Decision decide(double norm, bool after_rejection, const StepPolicy& policy);
