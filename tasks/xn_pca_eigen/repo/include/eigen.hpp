#pragma once
#include <vector>

#include "dense.hpp"

// The eigendecomposition of a real symmetric n x n matrix A, n >= 1.
struct EigenResult {
    std::vector<double> values;  // n eigenvalues
    Mat vectors;                 // n x n; COLUMN i is the eigenvector of values[i]
};

// Requirements on the result, with scale = max(1, largest |A(i, j)|):
//
//   - Order: values[0] >= values[1] >= ... >= values[n - 1], and column i of
//     `vectors` belongs to values[i].
//   - Accuracy: for every i, each component of A v_i - values[i] v_i is at
//     most 1e-10 * scale in magnitude. This holds for every symmetric
//     matrix of any size, not only for those that are diagonal or 2 x 2.
//   - Orthonormality: the columns have unit length and are mutually
//     orthogonal; every entry of transpose(V) V differs from the identity
//     by at most 1e-12. This also holds when eigenvalues are repeated.
//   - Sign: an eigenvector is only determined up to its sign. To make the
//     result reproducible, in every column the first component whose
//     magnitude exceeds 1e-9 is positive.
//
// Throws std::invalid_argument if A is empty or not square, or if A is not
// symmetric: some |A(i,j) - A(j,i)| exceeds 1e-9 * max(1, |A(i,j)|,
// |A(j,i)|).
EigenResult symmetric_eigen(const Mat& A);

