#include "tensor.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

// Position in the buffer of the element at `index` (which must be valid).
std::size_t position(const Tensor& t, const std::vector<std::size_t>& index) {
    std::size_t pos = t.offset;
    for (std::size_t d = 0; d < index.size(); ++d) pos += index[d] * t.strides[d];
    return pos;
}

}  // namespace

Tensor make_tensor(Shape shape, std::vector<double> values) {
    if (values.size() != numel(shape)) throw std::invalid_argument("make_tensor: wrong number of values");
    Tensor t;
    t.strides = contiguous_strides(shape);
    t.shape = std::move(shape);
    t.data = std::make_shared<std::vector<double>>(std::move(values));
    return t;
}

double at(const Tensor& t, const std::vector<std::size_t>& index) {
    if (index.size() != t.shape.size()) throw std::out_of_range("at: wrong number of indices");
    for (std::size_t d = 0; d < index.size(); ++d) {
        if (index[d] >= t.shape[d]) throw std::out_of_range("at: index out of range");
    }
    return t.data->at(position(t, index));
}

std::vector<double> to_vector(const Tensor& t) {
    std::vector<double> out;
    const std::size_t count = numel(t.shape);
    if (count == 0) return out;
    out.reserve(count);
    std::vector<std::size_t> index(t.shape.size(), 0);
    do {
        out.push_back(t.data->at(position(t, index)));
    } while (advance(index, t.shape));
    return out;
}

Tensor transpose(const Tensor& t, std::size_t ax0, std::size_t ax1) {
    if (ax0 >= t.shape.size() || ax1 >= t.shape.size()) throw std::invalid_argument("transpose: axis out of range");
    Tensor out = t;
    std::swap(out.shape[ax0], out.shape[ax1]);
    std::swap(out.strides[ax0], out.strides[ax1]);
    return out;
}

Tensor slice(const Tensor& t, std::size_t axis, std::size_t start, std::size_t stop, std::size_t step) {
    if (axis >= t.shape.size()) throw std::invalid_argument("slice: axis out of range");
    if (step == 0) throw std::invalid_argument("slice: step must be positive");
    const std::size_t end = std::min(stop, t.shape[axis]);
    Tensor out = t;
    if (start >= end) {
        out.shape[axis] = 0;
        return out;
    }
    out.shape[axis] = (end - start + step - 1) / step;
    out.offset = t.offset + start * t.strides[axis];
    out.strides[axis] = t.strides[axis] * step;
    return out;
}

Tensor expand(const Tensor& t, const Shape& target) {
    if (broadcast_shapes(t.shape, target) != target) throw std::invalid_argument("expand: cannot broadcast");
    const std::size_t lead = target.size() - t.shape.size();
    Tensor out = t;
    out.shape = target;
    out.strides.assign(target.size(), 0);
    for (std::size_t d = 0; d < t.shape.size(); ++d) {
        // An axis that is stretched repeats its single element.
        if (t.shape[d] == target[lead + d]) out.strides[lead + d] = t.strides[d];
    }
    return out;
}

