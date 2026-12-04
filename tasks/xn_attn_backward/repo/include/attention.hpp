#pragma once
#include <cstddef>

#include "mat.hpp"

// Single-head scaled dot-product self-attention over one sequence.
//
// X is n x d: one row per token. The first n_valid rows are real tokens, the
// remaining n - n_valid rows are padding.
struct AttnParams {
    Mat Wq;  // d x k   query projection
    Mat Wk;  // d x k   key projection
    Mat Wv;  // d x m   value projection
    Mat Wo;  // m x o   output projection
};

// Forward definition (all products are matrix products):
//
//   Q = X Wq          K = X Wk          V = X Wv
//   S(i, j) = (row i of Q) . (row j of K) / sqrt(k)      k = number of key columns
//   A       = masked_softmax(S, allowed)                 see softmax.hpp
//   Z = A V           Y = Z Wo
//
// Token i may attend to token j, i.e. position (i, j) is allowed, exactly when
//   - both i and j are real tokens (i < n_valid and j < n_valid), and
//   - causal is false, or j <= i (a token sees itself and earlier tokens).
// So padding is never attended to, and a padding row of A, Z and Y is zero.
struct AttnOut {
    Mat Y;  // n x o
    Mat A;  // n x n attention weights
    // Intermediate values kept for the backward pass.
    Mat X, Q, K, V, Z;
    std::size_t n_valid = 0;
    bool causal = false;
};

// Throws std::invalid_argument if X has no rows or no columns, if n_valid > n,
// if Wq, Wk or Wv do not have d rows, if Wq and Wk differ in their column
// count or have none, or if Wo does not have m rows. n_valid == 0 is valid
// (everything is padding and Y is zero).
AttnOut attention_forward(const Mat& X, const AttnParams& p, std::size_t n_valid, bool causal);

// Gradients of a scalar L with respect to the input and to every parameter.
struct AttnGrads {
    Mat dX;   // n x d
    Mat dWq;  // d x k
    Mat dWk;  // d x k
    Mat dWv;  // d x m
    Mat dWo;  // m x o
};

// Backward pass. `fwd` is the result of attention_forward(X, p, n_valid,
// causal) for the same p, and dY holds dL/dY (n x o). Returns the exact
// partial derivatives of L with respect to X, Wq, Wk, Wv and Wo, for L seen
// as a function of those five matrices through the forward definition above.
// Each of them is checked against central finite differences of the forward
// pass to an absolute tolerance of 1e-7.
//
// Throws std::invalid_argument if dY does not have the shape of fwd.Y.
AttnGrads attention_backward(const AttnOut& fwd, const AttnParams& p, const Mat& dY);

