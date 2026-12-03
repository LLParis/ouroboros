#include "conv2d.hpp"

#include <stdexcept>

std::size_t conv_out_size(std::size_t n, std::size_t k, std::size_t stride, std::size_t pad, std::size_t dil) {
    if (k == 0 || stride == 0 || dil == 0) throw std::invalid_argument("kernel, stride and dilation must be positive");
    const std::size_t span = dil * (k - 1) + 1;
    const std::size_t padded = n + 2 * pad;
    if (span > padded) return 0;
    return (padded - span) / stride + 1;
}

Plane conv2d(const Plane& in, const Plane& kernel, const ConvSpec& spec) {
    if (kernel.h == 0 || kernel.w == 0) throw std::invalid_argument("empty kernel");
    if (in.v.size() != in.h * in.w || kernel.v.size() != kernel.h * kernel.w) {
        throw std::invalid_argument("plane size mismatch");
    }
    const std::size_t out_h = conv_out_size(in.h, kernel.h, spec.stride_h, spec.pad_h, spec.dil_h);
    const std::size_t out_w = conv_out_size(in.w, kernel.w, spec.stride_w, spec.pad_w, spec.dil_w);
    if (out_h == 0 || out_w == 0) return Plane(0, 0);
    Plane out(out_h, out_w);
    const long rows = static_cast<long>(in.h), cols = static_cast<long>(in.w);
    for (std::size_t i = 0; i < out_h; ++i) {
        for (std::size_t j = 0; j < out_w; ++j) {
            const long y0 = static_cast<long>(i * spec.stride_h) - static_cast<long>(spec.pad_h);
            const long x0 = static_cast<long>(j * spec.stride_w) - static_cast<long>(spec.pad_w);
            double acc = 0.0;
            for (std::size_t a = 0; a < kernel.h; ++a) {
                const long y = y0 + static_cast<long>(a * spec.dil_h);
                if (y < 0) continue;
                if (y >= rows) break;
                for (std::size_t b = 0; b < kernel.w; ++b) {
                    const long x = x0 + static_cast<long>(b * spec.dil_w);
                    if (x < 0) continue;
                    if (x >= cols) break;
                    acc += in.at(std::size_t(y), std::size_t(x)) * kernel.at(a, b);
                }
            }
            out.at(i, j) = acc;
        }
    }
    return out;
}
