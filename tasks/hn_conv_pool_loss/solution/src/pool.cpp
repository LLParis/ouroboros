#include "pool.hpp"

#include <stdexcept>

PoolResult max_pool(const Tensor4& x, std::size_t window, std::size_t stride) {
    if (window == 0 || stride == 0) throw std::invalid_argument("pool: window and stride must be positive");
    if (x.h < window || x.w < window) throw std::invalid_argument("pool: window larger than the image");
    const std::size_t oh = (x.h - window) / stride + 1, ow = (x.w - window) / stride + 1;
    PoolResult r;
    r.out = Tensor4(x.n, x.c, oh, ow);
    r.argmax.resize(r.out.v.size());
    for (std::size_t n = 0; n < x.n; ++n) {
        for (std::size_t c = 0; c < x.c; ++c) {
            const std::size_t base = (n * x.c + c) * x.h * x.w;
            for (std::size_t i = 0; i < oh; ++i) {
                for (std::size_t j = 0; j < ow; ++j) {
                    std::size_t best = base + i * stride * x.w + j * stride;
                    for (std::size_t a = 0; a < window; ++a) {
                        for (std::size_t e = 0; e < window; ++e) {
                            const std::size_t idx = base + (i * stride + a) * x.w + j * stride + e;
                            if (x.v[idx] > x.v[best]) best = idx;
                        }
                    }
                    const std::size_t slot = r.out.flat(n, c, i, j);
                    r.out.v[slot] = x.v[best];
                    r.argmax[slot] = best;
                }
            }
        }
    }
    return r;
}

Tensor4 max_pool_backward(const Tensor4& x, const PoolResult& r, const Tensor4& dout) {
    if (!dout.same_shape(r.out) || r.argmax.size() != dout.v.size()) {
        throw std::invalid_argument("pool: dout has the wrong shape");
    }
    Tensor4 dx(x.n, x.c, x.h, x.w);
    for (std::size_t slot = 0; slot < dout.v.size(); ++slot) {
        if (r.argmax[slot] >= dx.v.size()) throw std::invalid_argument("pool: argmax outside the input");
        dx.v[r.argmax[slot]] += dout.v[slot];
    }
    return dx;
}
