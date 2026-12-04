#pragma once
#include <cstddef>
#include <vector>

#include "controller.hpp"
#include "ode_types.hpp"

struct Options {
    Tolerances tol;
    StepPolicy policy;
    double first_step = 0.0;         // magnitude of the first attempt; 0 means |t_end - t0| / 100
    std::size_t max_attempts = 100000;
    std::vector<double> sample_times;
};

struct Solution {
    double t = 0.0;
    State y;
    std::size_t accepted = 0, rejected = 0, evaluations = 0;
    std::vector<State> samples;  // one state per entry of sample_times
};

// Integrates y' = f(t, y) from (t0, y0) to t_end with bs23_step, error_norm
// and decide. t_end may lie before t0; the run then goes backward in time.
//
// Requirements:
//  1. No attempt reaches beyond t_end. The attempt that would is shortened
//     to end exactly there, and the returned t is exactly t_end (bitwise).
//     If t_end == t0 the result is y0 with no attempt and no evaluation.
//  2. A rejected attempt changes nothing but the step size: the next attempt
//     starts from the same t and y, with the same derivative there.
//  3. Work. f is evaluated once before the first attempt and exactly three
//     times per attempt, so evaluations == 1 + 3 * (accepted + rejected).
//  4. If more than max_attempts attempts would be needed, throws
//     std::runtime_error. (A run into a singularity ends this way.)
//  5. Samples. sample_times must be ordered in the direction of the run
//     (ties allowed) and lie between t0 and t_end inclusive, else
//     std::invalid_argument. samples[i] is the solution at sample_times[i]:
//     y0 itself at t0, the returned y itself at t_end, and otherwise the
//     cubic Hermite interpolant of the accepted step that contains the time,
//     built from the states and the derivatives at the two ends of that
//     step. Sampling never changes the steps taken.
// Also throws std::invalid_argument if first_step is negative or not finite,
// or max_attempts is 0.
Solution integrate(const Rhs& f, double t0, const State& y0, double t_end, const Options& options);
