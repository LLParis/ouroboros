#pragma once
#include <vector>

#include "mat.hpp"

// Row-wise softmax restricted to a set of allowed positions.
//
// `allowed` has S.rows * S.cols entries in the same row-major order as S; a
// nonzero entry marks position (i, j) as allowed. For every row i
//
//   P(i, j) = exp(S(i, j)) / sum of exp(S(i, k)) over the allowed k of row i
//
// at allowed positions, and P(i, j) is exactly 0 at every other position.
//
// Requirements:
//   - A row without any allowed position is all zeros.
//   - Scores at positions that are not allowed take no part in the result.
//     They may hold any value at all, including NaN and infinities.
//   - The allowed scores may be any finite doubles, of any magnitude. Each
//     entry of the result must be within 1e-12 of the mathematical value
//     defined above; in particular every row with an allowed position sums
//     to 1 and holds no NaN, whether the scores sit near +10000 or -10000.
//
// Throws std::invalid_argument if allowed.size() != S.rows * S.cols.
Mat masked_softmax(const Mat& S, const std::vector<char>& allowed);

// Backward pass of masked_softmax. P is a result of masked_softmax(S, allowed)
// and G holds dL/dP for some scalar L (same shape as P). Returns dL/dS: the
// exact partial derivatives of L with respect to every score, where each row
// of P depends on the same row of S only. Positions that were not allowed do
// not influence P, so their derivative is 0.
//
// Throws std::invalid_argument if P and G differ in shape.
Mat softmax_backward(const Mat& P, const Mat& G);

