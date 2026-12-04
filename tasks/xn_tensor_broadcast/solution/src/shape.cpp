#include "shape.hpp"

#include <algorithm>
#include <stdexcept>

std::size_t numel(const Shape& shape) {
    std::size_t n = 1;
    for (std::size_t extent : shape) n *= extent;
    return n;
}

std::vector<std::size_t> contiguous_strides(const Shape& shape) {
    std::vector<std::size_t> strides(shape.size(), 1);
    for (std::size_t d = shape.size(); d-- > 1;) strides[d - 1] = strides[d] * shape[d];
    return strides;
}

bool advance(std::vector<std::size_t>& index, const Shape& shape) {
    for (std::size_t d = shape.size(); d-- > 0;) {
        if (++index[d] < shape[d]) return true;
        index[d] = 0;
    }
    return false;
}

Shape broadcast_shapes(const Shape& a, const Shape& b) {
    const std::size_t rank = std::max(a.size(), b.size());
    Shape out(rank, 1);
    for (std::size_t k = 0; k < rank; ++k) {
        // k counts positions from the last axis.
        const std::size_t da = k < a.size() ? a[a.size() - 1 - k] : 1;
        const std::size_t db = k < b.size() ? b[b.size() - 1 - k] : 1;
        const std::size_t slot = rank - 1 - k;
        if (da == db || db == 1) {
            out[slot] = da;
        } else if (da == 1) {
            out[slot] = db;
        } else {
            throw std::invalid_argument("shapes do not broadcast");
        }
    }
    return out;
}

Shape reduced_shape(const Shape& in, const std::vector<std::size_t>& axes, bool keepdims) {
    std::vector<char> reduced(in.size(), 0);
    for (std::size_t axis : axes) {
        if (axis >= in.size()) throw std::invalid_argument("axis out of range");
        if (reduced[axis]) throw std::invalid_argument("axis listed twice");
        reduced[axis] = 1;
    }
    Shape out;
    for (std::size_t d = 0; d < in.size(); ++d) {
        if (!reduced[d]) {
            out.push_back(in[d]);
        } else if (keepdims) {
            out.push_back(1);
        }
    }
    return out;
}

