#include "tensor.hpp"

#include <stdexcept>
#include <utility>

Tensor::Tensor(std::vector<std::size_t> shape) : shape_(std::move(shape)) {
    strides_.assign(shape_.size(), 1);
    std::size_t total = 1;
    for (std::size_t i = shape_.size(); i-- > 0;) {
        strides_[i] = total;
        total *= shape_[i];
    }
    data_.assign(total, 0.0);
}

std::size_t Tensor::offset(const std::vector<std::size_t>& index) const {
    if (index.size() != shape_.size()) {
        throw std::out_of_range("wrong rank");
    }
    std::size_t pos = 0;
    for (std::size_t i = 0; i < index.size(); ++i) {
        if (index[i] >= shape_[i]) {
            throw std::out_of_range("coordinate past end of axis");
        }
        pos += index[i] * strides_[i];
    }
    return pos;
}

double& Tensor::at(const std::vector<std::size_t>& index) { return data_[offset(index)]; }
double Tensor::at(const std::vector<std::size_t>& index) const { return data_[offset(index)]; }

static bool advance(std::vector<std::size_t>& index, const std::vector<std::size_t>& shape) {
    for (std::size_t i = index.size(); i-- > 0;) {
        if (++index[i] < shape[i]) {
            return true;
        }
        index[i] = 0;
    }
    return false;
}

Tensor Tensor::permute(const std::vector<std::size_t>& axes) const {
    if (axes.size() != rank()) {
        throw std::invalid_argument("axes has the wrong length");
    }
    std::vector<bool> seen(rank(), false);
    for (std::size_t axis : axes) {
        if (axis >= rank() || seen[axis]) {
            throw std::invalid_argument("axes is not a permutation");
        }
        seen[axis] = true;
    }
    std::vector<std::size_t> out_shape(rank());
    for (std::size_t i = 0; i < rank(); ++i) {
        out_shape[i] = shape_[axes[i]];
    }
    Tensor out(out_shape);
    std::vector<std::size_t> o(rank(), 0), source(rank(), 0);
    do {
        for (std::size_t i = 0; i < rank(); ++i) {
            source[axes[i]] = o[i];
        }
        out.at(o) = at(source);
    } while (advance(o, out_shape));
    return out;
}

Tensor Tensor::contract(const Tensor& other, std::size_t axis, std::size_t other_axis) const {
    if (shape_[axis] != other.shape_[other_axis]) {
        throw std::invalid_argument("axis length mismatch");
    }
    std::vector<std::size_t> out_shape;
    for (std::size_t i = 0; i < rank(); ++i) {
        if (i != axis) out_shape.push_back(shape_[i]);
    }
    for (std::size_t i = 0; i < other.rank(); ++i) {
        if (i != other_axis) out_shape.push_back(other.shape_[i]);
    }
    Tensor out(out_shape);
    std::vector<std::size_t> o(out_shape.size(), 0), a(rank(), 0), b(other.rank(), 0);
    do {
        std::size_t k = 0;
        for (std::size_t i = 0; i < rank(); ++i) {
            if (i != axis) a[i] = o[k++];
        }
        for (std::size_t i = 0; i < other.rank(); ++i) {
            if (i != other_axis) b[i] = o[k++];
        }
        double sum = 0.0;
        for (std::size_t s = 0; s < shape_[axis]; ++s) {
            a[axis] = s;
            b[other_axis] = s;
            sum += at(a) * other.at(b);
        }
        out.at(o) = sum;
    } while (advance(o, out_shape));
    return out;
}
