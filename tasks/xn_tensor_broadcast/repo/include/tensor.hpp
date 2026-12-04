#pragma once
#include <cstddef>
#include <memory>
#include <vector>

#include "shape.hpp"

// A tensor is a view of a shared buffer. The element with index
// (i0, i1, ..., ik) is
//
//     (*data)[offset + i0 * strides[0] + i1 * strides[1] + ... + ik * strides[k]]
//
// Several tensors may share one buffer; a view never copies elements, so a
// write through one view is seen through every other view of the same
// element. Strides are counted in elements and are never negative; a stride
// may be 0 (the same element repeated along that axis).
struct Tensor {
    std::shared_ptr<std::vector<double>> data;
    Shape shape;
    std::vector<std::size_t> strides;
    std::size_t offset = 0;
};

// A new tensor with its own contiguous buffer holding `values` in row-major
// order. Throws std::invalid_argument if values.size() != numel(shape).
Tensor make_tensor(Shape shape, std::vector<double> values);

// The element at `index`. Throws std::out_of_range if index.size() differs
// from the number of axes or some index is not below its extent.
double at(const Tensor& t, const std::vector<std::size_t>& index);

// All elements of the tensor (the view, not the buffer) in row-major order of
// their indices.
std::vector<double> to_vector(const Tensor& t);

// A view with axes ax0 and ax1 exchanged: its element (..., i, ..., j, ...)
// is the element (..., j, ..., i, ...) of t. Throws std::invalid_argument if
// an axis is out of range.
Tensor transpose(const Tensor& t, std::size_t ax0, std::size_t ax1);

// A view that keeps, along `axis`, the positions start, start + step,
// start + 2 * step, ... that are below both `stop` and the extent of the
// axis, in that order; all other axes are unchanged. The result is empty
// along `axis` when no position qualifies. Any tensor may be sliced,
// including one that is already a slice, a transpose or an expanded view.
// Throws std::invalid_argument if axis is out of range or step is 0.
Tensor slice(const Tensor& t, std::size_t axis, std::size_t start, std::size_t stop, std::size_t step);

// A view of shape `target` that repeats t without copying: target must be
// exactly broadcast_shapes(t.shape, target). The element of the result at an
// index is the element of t found by dropping the indices of the added
// leading axes and using index 0 on every axis where t has extent 1.
// Throws std::invalid_argument if t cannot be broadcast to `target`.
Tensor expand(const Tensor& t, const Shape& target);

