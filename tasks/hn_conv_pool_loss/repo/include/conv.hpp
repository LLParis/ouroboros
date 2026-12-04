#pragma once
#include <vector>

#include "tensor4.hpp"

// Convolution layer (cross-correlation, the kernel is not flipped) with a
// square K x K kernel, one stride and one zero padding used on both axes.
//
// Weights: w is a Tensor4 of shape (out_channels, in_channels, K, K);
// b has one entry per output channel.
//
// Forward, for an input of shape (N, in_channels, H, W):
//   out(n, o, i, j) = b[o] + sum over c, a, e of
//       x(n, c, i * stride + a - pad, j * stride + e - pad) * w(o, c, a, e)
// where a read outside the image counts as zero. The output has
//   floor((H + 2 * pad - K) / stride) + 1 rows and
//   floor((W + 2 * pad - K) / stride) + 1 columns.
struct Conv2d {
    Tensor4 w, dw;
    std::vector<double> b, db;
    std::size_t stride, pad;

    // Parameters and gradient buffers start at zero. Throws
    // std::invalid_argument if a channel count, k or stride is 0.
    Conv2d(std::size_t in_channels, std::size_t out_channels, std::size_t k, std::size_t stride, std::size_t pad);

    // Throws std::invalid_argument if x has the wrong channel count or the
    // kernel does not fit into the padded image.
    Tensor4 forward(const Tensor4& x) const;

    // x is the input given to forward and dout the loss gradient with respect
    // to its output (same shape as that output, else std::invalid_argument).
    // Adds the exact gradients for w and b to dw and db and returns the exact
    // gradient with respect to x, for every stride, padding and shape that
    // forward accepts.
    Tensor4 backward(const Tensor4& x, const Tensor4& dout);

    void zero_grad();
};
