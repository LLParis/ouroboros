#include "ops.hpp"

#include <stdexcept>

namespace {

template <class Op>
Tensor broadcast_binary(const Tensor& a, const Tensor& b, Op op) {
    const Shape shape = broadcast_shapes(a.shape, b.shape);
    const std::vector<double> lhs = to_vector(expand(a, shape));
    const std::vector<double> rhs = to_vector(expand(b, shape));
    std::vector<double> out(lhs.size());
    for (std::size_t e = 0; e < out.size(); ++e) out[e] = op(lhs[e], rhs[e]);
    return make_tensor(shape, std::move(out));
}

}  // namespace

Tensor add(const Tensor& a, const Tensor& b) {
    return broadcast_binary(a, b, [](double x, double y) { return x + y; });
}

Tensor mul(const Tensor& a, const Tensor& b) {
    return broadcast_binary(a, b, [](double x, double y) { return x * y; });
}

Tensor sum(const Tensor& t, const std::vector<std::size_t>& axes, bool keepdims) {
    // The result with the reduced axes kept; this also validates the axes.
    const Shape kept = reduced_shape(t.shape, axes, true);
    const std::vector<std::size_t> kept_strides = contiguous_strides(kept);
    std::vector<double> out(numel(kept), 0.0);
    const std::size_t count = numel(t.shape);
    if (count > 0) {
        const std::vector<double> values = to_vector(t);
        std::vector<std::size_t> index(t.shape.size(), 0);
        std::size_t e = 0;
        do {
            std::size_t slot = 0;
            for (std::size_t d = 0; d < index.size(); ++d) {
                if (kept[d] == t.shape[d]) slot += index[d] * kept_strides[d];
            }
            out[slot] += values[e++];
        } while (advance(index, t.shape));
    }
    return make_tensor(reduced_shape(t.shape, axes, keepdims), std::move(out));
}

