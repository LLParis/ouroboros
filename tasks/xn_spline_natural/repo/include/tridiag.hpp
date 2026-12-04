#pragma once
#include <vector>

// Solves a tridiagonal linear system with n unknowns. Equation i reads
//
//   lower[i] * x[i - 1] + diag[i] * x[i] + upper[i] * x[i + 1] = rhs[i]
//
// where the terms that would reach outside 0..n-1 are absent: lower[0] and
// upper[n - 1] are present in the vectors but their values are ignored.
//
// The systems this library builds are strictly diagonally dominant; for
// such systems of any size n >= 1 the returned x must satisfy every equation
// to a relative accuracy of 1e-12.
//
// Throws std::invalid_argument if n == 0 or the four vectors do not all have
// n entries, and std::domain_error if the system cannot be solved because a
// zero pivot is met (for example diag[0] == 0).
std::vector<double> solve_tridiagonal(const std::vector<double>& lower, const std::vector<double>& diag,
                                      const std::vector<double>& upper, const std::vector<double>& rhs);

