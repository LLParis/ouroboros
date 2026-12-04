#pragma once
#include <cstddef>
#include <vector>

#include "tensor.hpp"

// Element-wise sum and product with broadcasting. The result has the shape
// broadcast_shapes(a.shape, b.shape) and its own contiguous buffer; its
// element at an index combines the elements of expand(a, shape) and
// expand(b, shape) at that index. The operands may be any views.
// Throws std::invalid_argument when the shapes do not broadcast.
Tensor add(const Tensor& a, const Tensor& b);
Tensor mul(const Tensor& a, const Tensor& b);

// Sum over the listed axes. The result has the shape
// reduced_shape(t.shape, axes, keepdims) and its own contiguous buffer; each
// of its elements is the sum of the elements of t whose indices agree with
// it on the axes that are not reduced. t may be any view. An empty axis list
// gives a copy of t.
// Throws std::invalid_argument in the cases listed for reduced_shape.
Tensor sum(const Tensor& t, const std::vector<std::size_t>& axes, bool keepdims);

