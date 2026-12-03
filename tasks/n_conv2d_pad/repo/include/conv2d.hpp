#pragma once
#include <cstddef>
#include <utility>
#include <vector>

// One channel of a tensor in row-major order: entry (y, x) is v[y * w + x].
struct Plane {
    std::size_t h, w;
    std::vector<double> v;
    Plane(std::size_t height, std::size_t width) : h(height), w(width), v(height * width, 0.0) {}
    Plane(std::size_t height, std::size_t width, std::vector<double> values)
        : h(height), w(width), v(std::move(values)) {}
    double& at(std::size_t y, std::size_t x) { return v[y * w + x]; }
    double at(std::size_t y, std::size_t x) const { return v[y * w + x]; }
};

// Every setting has one value for the vertical axis (h) and one for the
// horizontal axis (w); the two axes are independent.
struct ConvSpec {
    std::size_t stride_h = 1, stride_w = 1;  // step of the window between outputs
    std::size_t pad_h = 0, pad_w = 0;        // zeros added on both sides of the axis
    std::size_t dil_h = 1, dil_w = 1;        // distance between neighbouring kernel taps
};

// Output length along one axis. A kernel of k taps with dilation d spans
// d * (k - 1) + 1 input cells. With n input cells and p zeros added on each
// side, the output length is
//   floor((n + 2 * p - span) / stride) + 1
// and it is 0 when the span is longer than the padded input, n + 2 * p.
// Throws std::invalid_argument if k, stride or dil is 0.
std::size_t conv_out_size(std::size_t n, std::size_t k, std::size_t stride, std::size_t pad, std::size_t dil);

// Direct 2D cross-correlation (the kernel is not flipped), as in a
// convolution layer:
//   out(i, j) = sum over a, b of
//       in(i * stride_h + a * dil_h - pad_h, j * stride_w + b * dil_w - pad_w) * kernel(a, b)
// where a read outside the input counts as zero. The output has
// conv_out_size(...) rows and columns, each computed from its own axis. If
// either of them is 0 the result is the empty 0 x 0 plane. Throws
// std::invalid_argument if the kernel has no entries, if a stride or a
// dilation is 0, or if the v of a plane does not hold h * w values.
Plane conv2d(const Plane& in, const Plane& kernel, const ConvSpec& spec);
