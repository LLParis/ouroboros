#pragma once
#include <cstddef>
#include <vector>

#include "grid_ops.hpp"

struct CycleOptions {
    std::size_t pre = 2;         // Jacobi sweeps before the coarse correction
    std::size_t post = 2;        // Jacobi sweeps after it
    double omega = 2.0 / 3.0;    // Jacobi damping
    std::size_t gamma = 1;       // 1 = V-cycle, 2 = W-cycle
};

// One multigrid cycle for A u = f, starting from the guess u, defined
// recursively on the grid of f:
//   * On the one-point grid the equation is solved exactly.
//   * Otherwise: `pre` Jacobi sweeps; then the residual is restricted to the
//     coarser grid and the coarse error equation A e = (restricted residual)
//     is treated by `gamma` cycles in a row, the first starting from e = 0
//     and each next one from the previous result; then u is corrected by the
//     prolonged e; then `post` Jacobi sweeps.
// Throws std::invalid_argument if f is not a grid, u has another size, or
// gamma is 0.
Vec cycle(Vec u, const Vec& f, const CycleOptions& options);

struct SolveResult {
    Vec u;
    std::size_t cycles = 0;
    std::vector<double> history;  // history[k] = max norm of the residual after k cycles
    bool converged = false;
};

// Repeats cycle() from the guess u0 until the residual is small RELATIVE to
// the right-hand side:  max_norm(f - A u) <= tol * max_norm(f).  The test is
// made before the first cycle too, so a guess that is already good enough
// returns with 0 cycles. Stops unconverged after max_cycles cycles.
// history always has cycles + 1 entries. Because the test is relative,
// scaling f and u0 by the same positive factor changes neither the number
// of cycles nor `converged`.
// Throws std::invalid_argument for the reasons of cycle() or a negative tol.
SolveResult solve(const Vec& f, const Vec& u0, double tol, std::size_t max_cycles, const CycleOptions& options);
