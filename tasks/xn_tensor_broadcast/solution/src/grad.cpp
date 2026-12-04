#include "grad.hpp"

#include <stdexcept>

#include "ops.hpp"

Tensor unbroadcast(const Tensor& g, const Shape& shape) {
    if (broadcast_shapes(shape, g.shape) != g.shape) throw std::invalid_argument("unbroadcast: shape mismatch");
    const std::size_t lead = g.shape.size() - shape.size();
    std::vector<std::size_t> axes;
    for (std::size_t d = 0; d < lead; ++d) axes.push_back(d);
    for (std::size_t d = 0; d < shape.size(); ++d) {
        if (shape[d] == 1 && g.shape[lead + d] != 1) axes.push_back(lead + d);
    }
    return make_tensor(shape, to_vector(sum(g, axes, true)));
}

PairGrad add_backward(const Tensor& a, const Tensor& b, const Tensor& g) {
    if (g.shape != broadcast_shapes(a.shape, b.shape)) throw std::invalid_argument("add_backward: g shape");
    return {unbroadcast(g, a.shape), unbroadcast(g, b.shape)};
}

PairGrad mul_backward(const Tensor& a, const Tensor& b, const Tensor& g) {
    if (g.shape != broadcast_shapes(a.shape, b.shape)) throw std::invalid_argument("mul_backward: g shape");
    return {unbroadcast(mul(g, b), a.shape), unbroadcast(mul(g, a), b.shape)};
}

Tensor sum_backward(const Tensor& g, const Shape& in_shape, const std::vector<std::size_t>& axes, bool keepdims) {
    if (g.shape != reduced_shape(in_shape, axes, keepdims)) throw std::invalid_argument("sum_backward: g shape");
    const Tensor kept = make_tensor(reduced_shape(in_shape, axes, true), to_vector(g));
    return make_tensor(in_shape, to_vector(expand(kept, in_shape)));
}
