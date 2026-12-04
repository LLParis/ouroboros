#include "controller.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

double error_norm(const State& error, const State& y_old, const State& y_new, const Tolerances& tol) {
    if (error.size() != y_old.size() || error.size() != y_new.size()) throw std::invalid_argument("size mismatch");
    if (!(tol.rtol >= 0.0) || !(tol.atol >= 0.0) || (tol.rtol == 0.0 && tol.atol == 0.0)) {
        throw std::invalid_argument("bad tolerances");
    }
    if (error.empty()) return 0.0;
    double sum = 0.0;
    for (std::size_t i = 0; i < error.size(); ++i) {
        const double scale = tol.atol + tol.rtol * std::fabs(y_old[i]);
        const double ratio = error[i] / scale;
        sum += ratio * ratio;
    }
    return std::sqrt(sum);
}

Decision decide(double norm, bool after_rejection, const StepPolicy& policy) {
    if (norm < 0.0) throw std::invalid_argument("error norm cannot be negative");
    const bool accept = norm <= 1.0;
    double factor = std::clamp(policy.safety * std::pow(norm, -1.0 / 3.0), policy.min_factor, policy.max_factor);
    if (!accept) factor = std::min(factor, 1.0);
    return {accept, factor};
}
