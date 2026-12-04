#pragma once
#include <vector>

#include "conv.hpp"
#include "tensor4.hpp"

// A tiny classifier that chains the pieces of this library:
//   a = conv(x);  r = max(a, 0);  p = max_pool(r, window, pool_stride)
//   logits of sample n = all entries of p for that sample, in tensor order
//   loss = smoothed_cross_entropy(logits, N, classes, labels, smoothing)
// so the number of classes is channels * rows * columns of p.
struct TinyNet {
    Conv2d conv;
    std::size_t window, pool_stride;
    double smoothing;

    TinyNet(const Conv2d& layer, std::size_t pool_window, std::size_t stride, double label_smoothing);

    double loss(const Tensor4& x, const std::vector<std::size_t>& labels) const;

    // Returns the loss, adds the parameter gradients to conv.dw and conv.db,
    // and stores the gradient with respect to x in *dx when dx is not null.
    double loss_and_gradients(const Tensor4& x, const std::vector<std::size_t>& labels, Tensor4* dx);
};
