#pragma once
#include "ode_types.hpp"

struct StepResult {
    State y_new;   // third-order solution at t + h
    State error;   // y_new minus the embedded second-order solution
    State k_last;  // f(t + h, y_new)
};

// One step of the Bogacki-Shampine 3(2) pair from (t, y) with step h, given
// k1 = f(t, y):
//   k2 = f(t + h/2,   y + (h/2) k1)
//   k3 = f(t + 3h/4,  y + (3h/4) k2)
//   y_new = y + h (2/9 k1 + 1/3 k2 + 4/9 k3)
//   k4 = f(t + h, y_new)
//   y_low = y + h (7/24 k1 + 1/4 k2 + 1/3 k3 + 1/8 k4)
// f is evaluated exactly three times (k2, k3, k4); k1 is never recomputed.
// Throws std::invalid_argument if k1 does not have the size of y.
StepResult bs23_step(const Rhs& f, double t, const State& y, double h, const State& k1);
