#include "conv.hpp"

#include <algorithm>
#include <stdexcept>

namespace {

struct OutDims {
    std::size_t h, w;
};

OutDims output_dims(const Conv2d& layer, const Tensor4& x) {
    const std::size_t k = layer.w.h;
    if (x.c != layer.w.c) throw std::invalid_argument("conv: wrong number of input channels");
    if (x.h + 2 * layer.pad < k || x.w + 2 * layer.pad < k) throw std::invalid_argument("conv: kernel does not fit");
    return {(x.h + 2 * layer.pad - k) / layer.stride + 1, (x.w + 2 * layer.pad - k) / layer.stride + 1};
}

}  // namespace

Conv2d::Conv2d(std::size_t in_channels, std::size_t out_channels, std::size_t k, std::size_t stride_, std::size_t pad_)
    : w(out_channels, in_channels, k, k),
      dw(out_channels, in_channels, k, k),
      b(out_channels, 0.0),
      db(out_channels, 0.0),
      stride(stride_),
      pad(pad_) {
    if (in_channels == 0 || out_channels == 0 || k == 0 || stride_ == 0) throw std::invalid_argument("conv: zero size");
}

Tensor4 Conv2d::forward(const Tensor4& x) const {
    const OutDims dims = output_dims(*this, x);
    const std::size_t k = w.h;
    const long rows = static_cast<long>(x.h), cols = static_cast<long>(x.w);
    Tensor4 out(x.n, w.n, dims.h, dims.w);
    for (std::size_t n = 0; n < x.n; ++n) {
        for (std::size_t o = 0; o < w.n; ++o) {
            for (std::size_t i = 0; i < dims.h; ++i) {
                for (std::size_t j = 0; j < dims.w; ++j) {
                    double acc = b[o];
                    for (std::size_t c = 0; c < x.c; ++c) {
                        for (std::size_t a = 0; a < k; ++a) {
                            const long y = static_cast<long>(i * stride + a) - static_cast<long>(pad);
                            if (y < 0 || y >= rows) continue;
                            for (std::size_t e = 0; e < k; ++e) {
                                const long xx = static_cast<long>(j * stride + e) - static_cast<long>(pad);
                                if (xx < 0 || xx >= cols) continue;
                                acc += x.at(n, c, std::size_t(y), std::size_t(xx)) * w.at(o, c, a, e);
                            }
                        }
                    }
                    out.at(n, o, i, j) = acc;
                }
            }
        }
    }
    return out;
}

Tensor4 Conv2d::backward(const Tensor4& x, const Tensor4& dout) {
    const OutDims dims = output_dims(*this, x);
    if (dout.n != x.n || dout.c != w.n || dout.h != dims.h || dout.w != dims.w) {
        throw std::invalid_argument("conv: dout has the wrong shape");
    }
    const std::size_t k = w.h;
    const long rows = static_cast<long>(x.h), cols = static_cast<long>(x.w);
    Tensor4 dx(x.n, x.c, x.h, x.w);
    for (std::size_t n = 0; n < x.n; ++n) {
        for (std::size_t o = 0; o < w.n; ++o) {
            for (std::size_t i = 0; i < dims.h; ++i) {
                for (std::size_t j = 0; j < dims.w; ++j) {
                    const double g = dout.at(n, o, i, j);
                    db[o] += g;
                    for (std::size_t c = 0; c < x.c; ++c) {
                        for (std::size_t a = 0; a < k; ++a) {
                            const long row = static_cast<long>(i * stride + a) - static_cast<long>(pad);
                            if (row < 0 || row >= rows) continue;
                            for (std::size_t e = 0; e < k; ++e) {
                                const long col = static_cast<long>(j * stride + e) - static_cast<long>(pad);
                                if (col < 0 || col >= cols) continue;
                                dw.at(o, c, a, e) += g * x.at(n, c, std::size_t(row), std::size_t(col));
                                dx.at(n, c, std::size_t(row), std::size_t(col)) += g * w.at(o, c, a, e);
                            }
                        }
                    }
                }
            }
        }
    }
    return dx;
}

void Conv2d::zero_grad() {
    std::fill(dw.v.begin(), dw.v.end(), 0.0);
    std::fill(db.begin(), db.end(), 0.0);
}
