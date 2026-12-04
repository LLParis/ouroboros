#pragma once
#include "smallmat.hpp"

// Routines for symmetric positive definite (SPD) matrices of any size n >= 1.
//
// Argument checks shared by all three functions, in this order:
//   - std::invalid_argument if A is empty or not square, or if A is not
//     symmetric: some |A(i,j) - A(j,i)| exceeds 1e-9 * max(1, |A(i,j)|,
//     |A(j,i)|);
//   - std::domain_error if A is not positive definite. No function may
//     return NaN or a factor with a non-positive diagonal for such a matrix
//     (examples: [[1, 2], [2, 1]], the zero matrix, a matrix holding NaN).

// The lower-triangular matrix L with positive diagonal and L * transpose(L)
// == A. Entries above the diagonal are exactly 0.
Matrix cholesky(const Matrix& A);

// The solution X of A X = B, where B may have any number of columns.
// Additionally throws std::invalid_argument if B.rows != n.
Matrix solve_spd(const Matrix& A, const Matrix& B);

// The natural logarithm of det(A). The result must be accurate to 1e-9
// relative whenever it is representable, also when det(A) itself is far
// outside the range of double (for instance for the 3 x 3 diagonal matrix
// with entries 1e200, 1e200, 1e150, or for one with entries 1e-200).
double logdet_spd(const Matrix& A);

