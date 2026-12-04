#pragma once
#include <cstddef>
#include <functional>

struct QuadOptions {
    double abs_tol = 1e-10;
    double rel_tol = 1e-10;
    std::size_t max_intervals = 500;
};

struct QuadResult {
    double value = 0.0;
    double error = 0.0;           // estimated absolute error of value
    std::size_t intervals = 0;    // subintervals in the final partition
    std::size_t evaluations = 0;  // calls of f
    bool converged = false;
};

// Adaptive integration of f from a to b with the 15-point Gauss-Kronrod rule
// of gk15.hpp.
//
// Limits:
//   - a and b may be finite or infinite (either one or both), but not NaN.
//     b < a gives the negated integral from b to a (with the same error,
//     intervals, evaluations and convergence). a == b gives value 0, error 0,
//     0 intervals, 0 evaluations, converged, without calling f.
//   - A range with an infinite end is first mapped onto a finite one by a
//     smooth change of variable; f is only ever called at finite points, and
//     for finite a and b only at points strictly between a and b, so
//     integrable singularities at a finite end are fine.
//
// Result:
//   - the range is covered by a partition into subintervals, each with its
//     own rule estimate; value and error are the sums of those estimates over
//     the final partition, and intervals is the size of that partition;
//   - evaluations is the exact number of calls of f made by this call.
//
// Tolerance and termination:
//   - the result is accepted when error <= max(abs_tol, rel_tol * |value|);
//     converged is true exactly when the returned result is accepted;
//   - refinement stops at the first accepted partition, or when the
//     partition has max_intervals subintervals (it never has more), or when
//     no subinterval can be split further in floating point;
//   - refinement is spent where it is needed most: with the default options,
//     x^(-1/2) and log(x) on [0, 1] and 1 / ((x - 0.3)^2 + 1e-4) on [0, 1]
//     each converge using at most 100 subintervals.
//
// Throws std::invalid_argument if a or b is NaN, if abs_tol or rel_tol is
// negative or NaN, if both are 0, or if max_intervals is 0.
QuadResult integrate(const std::function<double(double)>& f, double a, double b, const QuadOptions& options = {});

