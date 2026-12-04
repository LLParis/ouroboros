#pragma once
#include <cstddef>
#include <vector>

#include "jacobian.hpp"

// Solves the n x n linear system A x = b; A is given row-major.
//
// Returns true and stores the solution in x when A is nonsingular; for a
// well-conditioned A the solution is accurate to a relative error of 1e-12.
// Every nonsingular matrix must be handled, whatever the positions of its
// zero entries (for example a matrix with a zero in its top-left corner).
// Returns false, leaving x untouched, when A is singular; this must be the
// outcome at least when A has a zero row or column, or two rows of which one
// is the other multiplied by a power of two.
//
// Throws std::invalid_argument if n == 0, A.size() != n * n or
// b.size() != n.
bool solve_linear(std::vector<double> A, std::vector<double> b, std::size_t n, std::vector<double>& x);

enum class NewtonStatus { Converged, MaxIterations, Singular, LineSearchFailed };

struct NewtonOptions {
    double tol = 1e-10;
    std::size_t max_iter = 50;
    std::size_t max_halvings = 30;
};

struct NewtonResult {
    std::vector<double> x;       // the last accepted point
    double residual = 0.0;       // max_i |F_i(x)| at that point
    std::size_t iterations = 0;  // number of accepted steps
    std::size_t halvings = 0;    // number of times a step length was halved, in total
    NewtonStatus status = NewtonStatus::Converged;
};

// Damped Newton iteration for F(x) = 0, where F maps n values to n values.
// The contract, in the order in which the conditions are examined at the
// current point x (initially x0):
//
//   1. If max_i |F_i(x)| <= tol, stop with Converged.
//   2. If `iterations` has reached max_iter, stop with MaxIterations.
//   3. The Newton direction d solves J(x) d = -F(x), with J from jacobian().
//      If that system is singular (solve_linear returns false), stop with
//      Singular.
//   4. The step lengths t = 1, 1/2, 1/4, ... are tried in that order. The
//      first t for which the Euclidean norm of F(x + t d) is strictly
//      smaller than the Euclidean norm of F(x) is accepted: x + t d becomes
//      the current point and `iterations` grows by one. A trial point at
//      which the norm is not a number does not qualify. Moving on from one
//      t to the next is one halving. At most max_halvings halvings are made
//      per step, so the smallest t that is tried is 2^-max_halvings; if
//      that one fails as well, stop with LineSearchFailed.
//
// In every case x is the last accepted point (x0 if no step was accepted)
// and `residual` is evaluated there. `halvings` counts all halvings made,
// including those of a line search that failed.
//
// Throws std::invalid_argument if x0 is empty or F does not return exactly
// x0.size() values, and whenever jacobian() throws.
NewtonResult newton_solve(const DualFn& F, const std::vector<double>& x0, NewtonOptions options);

