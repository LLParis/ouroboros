#include "net.hpp"

#include "loss.hpp"
#include "pool.hpp"

namespace {

Tensor4 relu(const Tensor4& a) {
    Tensor4 r = a;
    for (double& e : r.v) e = e > 0.0 ? e : 0.0;
    return r;
}

}  // namespace

TinyNet::TinyNet(const Conv2d& layer, std::size_t pool_window, std::size_t stride, double label_smoothing)
    : conv(layer), window(pool_window), pool_stride(stride), smoothing(label_smoothing) {}

double TinyNet::loss(const Tensor4& x, const std::vector<std::size_t>& labels) const {
    const PoolResult p = max_pool(relu(conv.forward(x)), window, pool_stride);
    const std::size_t classes = p.out.c * p.out.h * p.out.w;
    return smoothed_cross_entropy(p.out.v, x.n, classes, labels, smoothing).loss;
}

double TinyNet::loss_and_gradients(const Tensor4& x, const std::vector<std::size_t>& labels, Tensor4* dx) {
    const Tensor4 a = conv.forward(x);
    const Tensor4 r = relu(a);
    const PoolResult p = max_pool(r, window, pool_stride);
    const std::size_t classes = p.out.c * p.out.h * p.out.w;
    const LossResult l = smoothed_cross_entropy(p.out.v, x.n, classes, labels, smoothing);
    Tensor4 dp = p.out;
    dp.v = l.dlogits;
    Tensor4 da = max_pool_backward(r, p, dp);
    for (std::size_t i = 0; i < da.v.size(); ++i) {
        if (!(a.v[i] > 0.0)) da.v[i] = 0.0;
    }
    const Tensor4 grad_x = conv.backward(x, da);
    if (dx) *dx = grad_x;
    return l.loss;
}
