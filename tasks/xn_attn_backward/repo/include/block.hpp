#pragma once
#include <cstddef>

#include "attention.hpp"
#include "mat.hpp"

// A residual attention block with a squared-error loss against a target T.
//
//   H    = X + Y                 Y = attention_forward(X, p, n_valid, causal).Y
//   loss = sum over real tokens i < n_valid and all columns c of
//              (H(i, c) - T(i, c))^2
//          divided by (2 * n_valid * d)
//
// Padding rows take no part in the loss. The loss is thus half the mean
// squared error over the entries of the real tokens.
struct BlockResult {
    double loss = 0.0;
    Mat H;            // n x d
    AttnGrads grads;  // exact partial derivatives of `loss`
};

// Computes H, the loss, and the exact partial derivatives of the loss with
// respect to X (grads.dX) and to the four parameter matrices, for the loss
// seen as a function of X, Wq, Wk, Wv and Wo with T fixed. They are checked
// against central finite differences of `loss` to an absolute tolerance of
// 1e-7.
//
// Throws std::invalid_argument if n_valid == 0, if T does not have the shape
// of X, if Wo.cols != X.cols, and in every case in which attention_forward
// throws.
BlockResult block_loss(const Mat& X, const Mat& T, const AttnParams& p, std::size_t n_valid, bool causal);

