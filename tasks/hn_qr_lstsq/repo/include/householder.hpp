#pragma once
#include <cstddef>
#include <vector>

#include "matrix.hpp"

// A QR factorization A = Q R of an m x n matrix A with m >= n >= 1: Q is an
// m x m orthogonal matrix, kept in implicit form, and R is n x n upper
// triangular (the top of the m x n triangular factor; the rest is zero).
// The members are internal to src/householder.cpp; use the functions below.
struct QRFactor {
    std::size_t m = 0, n = 0;
    Matrix V;                  // m x n
    std::vector<double> beta;  // n entries
    Matrix R;                  // n x n
};

// Factorizes A. Throws std::invalid_argument if A is empty, has more columns
// than rows, or holds an entry that is not finite.
//
// Requirements, for every finite A (including rank-deficient matrices with
// zero or repeated columns, matrices that are already upper triangular, and
// columns that are almost parallel to a coordinate axis):
//   - no returned or derived value is NaN or infinite;
//   - thin_q(F) * r_factor(F) equals A to within 1e-12 * max|A(i, j)| in
//     every entry;
//   - Q is orthogonal to within 1e-12: the columns of thin_q(F) are
//     orthonormal, and apply_q(F, apply_qt(F, B)) returns B;
//   - |R(k, k)| is the distance of column k of A from the span of columns
//     0 .. k-1 (from the origin for k == 0); in particular R(k, k) == 0 for a
//     zero column;
//   - the factorization is scale invariant: for any s between 1e-200 and
//     1e200, factoring s * A yields s * R and the same Q, up to a relative
//     1e-12. (The signs of the diagonal of R are otherwise unspecified.)
QRFactor qr_factor(const Matrix& A);

// R: n x n with every entry below the diagonal exactly 0.
Matrix r_factor(const QRFactor& F);

// The first n columns of Q: an m x n matrix with orthonormal columns.
Matrix thin_q(const QRFactor& F);

// Q^T B and Q B for a matrix B with m rows and any number of columns.
// Throw std::invalid_argument if B.rows != m.
Matrix apply_qt(const QRFactor& F, const Matrix& B);
Matrix apply_q(const QRFactor& F, const Matrix& B);

