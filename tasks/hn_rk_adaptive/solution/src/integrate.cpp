#include "integrate.hpp"

#include <cmath>
#include <stdexcept>

#include "rk_step.hpp"

namespace {

// Cubic Hermite interpolant on a step of length `step` that starts at state
// y0 with derivative f0 and ends at y1 with derivative f1; theta in [0, 1].
State hermite(const State& y0, const State& f0, const State& y1, const State& f1, double step, double theta) {
    State out(y0.size());
    for (std::size_t i = 0; i < y0.size(); ++i) {
        const double diff = y1[i] - y0[i];
        const double bend = (1.0 - 2.0 * theta) * diff + (theta - 1.0) * step * f0[i] + theta * step * f1[i];
        out[i] = (1.0 - theta) * y0[i] + theta * y1[i] + theta * (theta - 1.0) * bend;
    }
    return out;
}

}  // namespace

Solution integrate(const Rhs& f, double t0, const State& y0, double t_end, const Options& options) {
    if (!(options.first_step >= 0.0) || !std::isfinite(options.first_step)) throw std::invalid_argument("bad first step");
    if (options.max_attempts == 0) throw std::invalid_argument("max_attempts must be positive");
    const double span = t_end - t0;
    const double dir = span >= 0.0 ? 1.0 : -1.0;
    const std::vector<double>& times = options.sample_times;
    for (std::size_t i = 0; i < times.size(); ++i) {
        const bool inside = dir * (times[i] - t0) >= 0.0 && dir * (t_end - times[i]) >= 0.0;
        if (!inside || (i > 0 && dir * (times[i] - times[i - 1]) < 0.0)) throw std::invalid_argument("bad sample times");
    }
    Solution out;
    out.t = t0;
    out.y = y0;
    std::size_t next_sample = 0;
    while (next_sample < times.size() && times[next_sample] == t0) {
        out.samples.push_back(y0);
        ++next_sample;
    }
    if (span == 0.0) return out;
    State k1(y0.size());
    f(t0, y0, k1);
    out.evaluations = 1;
    double t = t0;
    State y = y0;
    double h = dir * (options.first_step > 0.0 ? options.first_step : std::fabs(span) / 100.0);
    bool after_rejection = false;
    std::size_t attempts = 0;
    while (dir * (t_end - t) > 0.0) {
        if (++attempts > options.max_attempts) throw std::runtime_error("too many attempts");
        double step = h;
        bool last = false;
        if (dir * (t + step - t_end) >= 0.0) {
            step = t_end - t;
            last = true;
        }
        const StepResult r = bs23_step(f, t, y, step, k1);
        out.evaluations += 3;
        const Decision d = decide(error_norm(r.error, y, r.y_new, options.tol), after_rejection, options.policy);
        if (d.accept) {
            const double t_new = last ? t_end : t + step;
            while (next_sample < times.size() && dir * (times[next_sample] - t_new) <= 0.0) {
                const double s = times[next_sample];
                out.samples.push_back(s == t_new ? r.y_new : hermite(y, k1, r.y_new, r.k_last, step, (s - t) / step));
                ++next_sample;
            }
            t = t_new;
            y = r.y_new;
            k1 = r.k_last;
            ++out.accepted;
            after_rejection = false;
        } else {
            ++out.rejected;
            after_rejection = true;
        }
        h = step * d.factor;
    }
    out.t = t;
    out.y = y;
    return out;
}
