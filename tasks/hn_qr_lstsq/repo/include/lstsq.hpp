#pragma once
#include <vector>

#include "matrix.hpp"

struct LstsqResult {
    std::vector<double> x;         // n entries
    std::vector<double> residual;  // m entries: b - A x for the returned x
    double residual_norm = 0.0;    // the Euclidean length of `residual`
};

// The x that minimizes the Euclidean length of A x - b, for an m x n matrix A
// with m >= n >= 1 and a vector b with m entries.
//
//   - Throws std::invalid_argument for the inputs qr_factor rejects, when
//     b.size() != m, or when b holds an entry that is not finite.
//   - Throws std::domain_error when A does not have full column rank to
//     working precision: precisely, when for some column k the distance of
//     column k from the span of the columns before it is at most 1e-10 times
//     the length of column k (a zero column included). This test depends only
//     on the directions of the columns, never on their scale; every other
//     matrix must be accepted.
//   - Accuracy: for a well-conditioned A (condition number up to 1e4) x is
//     correct to 1e-10 relative; at every scale between 1e-200 and 1e200 the
//     solution of (s A) x = s b is the solution of A x = b.
//   - `residual` and `residual_norm` describe the returned x, as stated
//     above, to within 1e-12 relative to the length of b; for a b in the
//     range of A they are zero up to rounding.
LstsqResult lstsq(const Matrix& A, const std::vector<double>& b);

