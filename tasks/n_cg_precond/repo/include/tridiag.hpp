#pragma once
#include <vector>

// Tridiagonal matrix. lower[i] couples row i to column i - 1 (lower[0] is unused)
// and upper[i] couples row i to column i + 1 (the last entry of upper is unused).
// All three vectors have one entry per row, and the coefficients may vary by row.
struct Tridiag {
    std::vector<double> lower, diag, upper;
};

std::vector<double> multiply(const Tridiag& t, const std::vector<double>& x);

// Solves t x = rhs by elimination without pivoting. Any size from one row up is
// allowed. The matrix must be diagonally dominant or positive definite.
std::vector<double> solve(const Tridiag& t, std::vector<double> rhs);
