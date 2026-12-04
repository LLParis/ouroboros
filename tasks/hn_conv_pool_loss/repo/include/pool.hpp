#pragma once
#include <vector>

#include "tensor4.hpp"

struct PoolResult {
    Tensor4 out;
    // For every entry of out (same order as out.v): the flat index into the
    // input tensor of the element that was selected.
    std::vector<std::size_t> argmax;
};

// Max pooling without padding. Each channel of each sample is pooled on its
// own. Output entry (i, j) is the maximum over the window whose top-left
// corner is (i * stride, j * stride) and that is `window` rows by `window`
// columns. Windows may overlap (stride < window) or leave gaps
// (stride > window). The output has floor((H - window) / stride) + 1 rows and
// floor((W - window) / stride) + 1 columns.
// If several elements of a window share the maximum, the selected one is the
// first in row-major order (top row first, then leftmost).
// Throws std::invalid_argument if window or stride is 0 or the window is
// larger than the image.
PoolResult max_pool(const Tensor4& x, std::size_t window, std::size_t stride);

// Gradient of max_pool with respect to x: every output entry passes its
// gradient to the element it selected and to no other. An element selected
// by several windows receives the sum. x supplies the input shape; dout must
// have the shape of r.out (else std::invalid_argument).
Tensor4 max_pool_backward(const Tensor4& x, const PoolResult& r, const Tensor4& dout);
