#pragma once
#include <cstddef>
#include <vector>

// Conventions shared by the whole library
// ---------------------------------------
// * A Tensor4 holds a batch of images in NCHW order, row-major: entry
//   (n, c, y, x) is v[((n * C + c) * H + y) * W + x]. H counts rows and W
//   counts columns; the two are independent and may differ.
// * A "flat index" always means an index into v of the tensor in question.
// * Backward functions receive the gradient of a scalar loss with respect to
//   their output and return the gradient with respect to their input.
// * Parameter gradients are ADDED to the owner's buffers (dw, db) and stay
//   there until zero_grad(); every sample, every output position and every
//   channel contributes.
// * Invalid shapes and sizes throw std::invalid_argument.
struct Tensor4 {
    std::size_t n = 0, c = 0, h = 0, w = 0;
    std::vector<double> v;
    Tensor4() = default;
    Tensor4(std::size_t batch, std::size_t channels, std::size_t height, std::size_t width)
        : n(batch), c(channels), h(height), w(width), v(batch * channels * height * width, 0.0) {}
    std::size_t flat(std::size_t in, std::size_t ic, std::size_t y, std::size_t x) const {
        return ((in * c + ic) * h + y) * w + x;
    }
    double& at(std::size_t in, std::size_t ic, std::size_t y, std::size_t x) { return v[flat(in, ic, y, x)]; }
    double at(std::size_t in, std::size_t ic, std::size_t y, std::size_t x) const { return v[flat(in, ic, y, x)]; }
    bool same_shape(const Tensor4& o) const { return n == o.n && c == o.c && h == o.h && w == o.w; }
};
