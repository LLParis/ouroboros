#pragma once
#include <cstddef>
#include <vector>

#include "csr.hpp"

struct CgOptions {
    double rtol = 1e-10;          // relative tolerance, see below
    double atol = 0.0;            // absolute tolerance, see below
    std::size_t max_iter = 1000;  // iteration limit
    bool jacobi = true;           // Jacobi (diagonal) preconditioning
    std::vector<double> x0;       // initial guess; empty means the zero vector
};

struct CgResult {
    std::vector<double> x;       // the returned approximation
    std::size_t iterations = 0;  // conjugate gradient steps taken
    double residual_norm = 0.0;  // see below
    bool converged = false;      // see below
};

// Solves A x = b for a symmetric positive definite A with the conjugate
// gradient method, optionally preconditioned.
//
// Preconditioning: with jacobi == false no preconditioner is used. With
// jacobi == true the preconditioner is the diagonal part of A; in particular
// any system whose matrix is diagonal is solved in exactly one iteration.
//
// Tolerance: let tol = max(rtol * ||b||, atol), with ||.|| the Euclidean
// norm. The iterate x is acceptable when ||b - A x|| <= tol (the plain
// residual, never a preconditioned or rescaled one). The initial guess
// counts as iteration 0: if it is acceptable, it is returned with
// iterations == 0.
//
// Result:
//   - residual_norm is ||b - A x|| for the returned x;
//   - converged is true exactly when the returned x is acceptable;
//   - the solver stops at the first acceptable iterate, or after max_iter
//     iterations (then iterations == max_iter and x is the last iterate,
//     acceptable or not). max_iter == 0 returns the initial guess.
//
// Special cases:
//   - n == 0: empty x, iterations 0, converged;
//   - b is the zero vector: x is exactly the zero vector (whatever x0 is),
//     iterations 0, residual_norm 0, converged.
//
// Errors:
//   - std::invalid_argument if A is not square, b.size() != n, or x0 is
//     neither empty nor of size n;
//   - std::domain_error if jacobi == true and some diagonal entry of A is not
//     positive (an entry that is not stored counts as 0);
//   - std::domain_error if the iteration meets evidence that A is not
//     positive definite; for example for b = (1, 1) and A = -I, or
//     A = diag(1, -1) with jacobi == false, or A = [[1, 2], [2, 1]] and
//     b = (1, 0) with or without jacobi. It never returns NaN for such input.
CgResult pcg(const CsrMatrix& A, const std::vector<double>& b, const CgOptions& options = {});

