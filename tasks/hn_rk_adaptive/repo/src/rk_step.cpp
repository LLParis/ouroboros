#include "rk_step.hpp"

#include <stdexcept>

StepResult bs23_step(const Rhs& f, double t, const State& y, double h, const State& k1) {
    const std::size_t n = y.size();
    if (k1.size() != n) throw std::invalid_argument("k1 must have the size of the state");
    State stage(n), k2(n), k3(n);
    StepResult out;
    out.y_new.resize(n);
    out.error.resize(n);
    out.k_last.resize(n);
    for (std::size_t i = 0; i < n; ++i) stage[i] = y[i] + 0.5 * h * k1[i];
    f(t + 0.5 * h, stage, k2);
    for (std::size_t i = 0; i < n; ++i) stage[i] = y[i] + 0.75 * h * k1[i];
    f(t + 0.75 * h, stage, k3);
    for (std::size_t i = 0; i < n; ++i) {
        out.y_new[i] = y[i] + h * (2.0 / 9.0 * k1[i] + 1.0 / 3.0 * k2[i] + 4.0 / 9.0 * k3[i]);
    }
    f(t + h, out.y_new, out.k_last);
    for (std::size_t i = 0; i < n; ++i) {
        const double low = y[i] + h * (7.0 / 24.0 * k1[i] + 0.25 * k2[i] + 1.0 / 3.0 * k3[i] + 0.125 * out.k_last[i]);
        out.error[i] = out.y_new[i] - low;
    }
    return out;
}
