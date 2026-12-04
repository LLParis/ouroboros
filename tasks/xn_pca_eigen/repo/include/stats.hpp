#pragma once
#include <vector>

#include "dense.hpp"

// Descriptive statistics of a data set X with n observations (rows) and d
// features (columns).

// The mean of every column. Throws std::invalid_argument if X has no rows or
// no columns.
std::vector<double> column_means(const Mat& X);

// The d x d sample covariance matrix with the unbiased normalization:
//
//   C(j, k) = sum over observations i of (X(i,j) - mean_j) * (X(i,k) - mean_k)
//             divided by (n - 1)
//
// Requirements:
//   - The result is exactly symmetric: C(j, k) == C(k, j) bit for bit.
//   - Adding a constant to a column does not change the covariance, and the
//     computed result must reflect that even when the constant is huge
//     compared to the spread of the data: for values of the form 1e8 + u
//     with u of order 1, every entry must agree with the covariance of the
//     u alone to a relative error of 1e-6.
//
// Throws std::invalid_argument if n < 2 or d == 0.
Mat covariance(const Mat& X);

// The d x d correlation matrix: C(j, k) / sqrt(C(j, j) * C(k, k)), with a
// diagonal of exactly 1. Throws std::domain_error if some column has zero
// variance, and std::invalid_argument in the cases listed for covariance.
Mat correlation(const Mat& X);

