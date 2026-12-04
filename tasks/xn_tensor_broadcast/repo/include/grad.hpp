#pragma once
#include <cstddef>
#include <vector>

#include "tensor.hpp"

// Backward helpers. In all of them L is some scalar that depends on the
// result of an operation, g holds dL/d(result), and the function returns the
// exact partial derivatives of L with respect to the operand(s). Every
// returned tensor has exactly the shape of the operand it belongs to and its
// own contiguous buffer.

// For an operand of shape `shape` that was broadcast to g.shape: every
// operand element was copied to one or more result positions, and its
// derivative is the sum of g over exactly those positions.
// Throws std::invalid_argument unless broadcast_shapes(shape, g.shape) ==
// g.shape.
Tensor unbroadcast(const Tensor& g, const Shape& shape);

struct PairGrad {
    Tensor da;  // shape of a
    Tensor db;  // shape of b
};

// Derivatives for result = add(a, b) and result = mul(a, b).
// Throws std::invalid_argument unless g.shape is
// broadcast_shapes(a.shape, b.shape).
PairGrad add_backward(const Tensor& a, const Tensor& b, const Tensor& g);
PairGrad mul_backward(const Tensor& a, const Tensor& b, const Tensor& g);

// Derivative for result = sum(t, axes, keepdims) where t has shape in_shape;
// the returned tensor has shape in_shape.
// Throws std::invalid_argument unless g.shape is
// reduced_shape(in_shape, axes, keepdims).
Tensor sum_backward(const Tensor& g, const Shape& in_shape, const std::vector<std::size_t>& axes, bool keepdims);

