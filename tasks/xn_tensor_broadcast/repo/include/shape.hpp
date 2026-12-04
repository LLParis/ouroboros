#pragma once
#include <cstddef>
#include <vector>

// The extent of a tensor along each of its axes. A shape with no axes
// describes a single number. An axis may have extent 0 (no elements).
using Shape = std::vector<std::size_t>;

// Number of elements: the product of the extents, 1 for a shape without axes.
std::size_t numel(const Shape& shape);

// Strides, counted in elements, of a tensor stored contiguously in row-major
// order (the last index varies fastest).
std::vector<std::size_t> contiguous_strides(const Shape& shape);

// Steps `index` to the next position of `shape` in row-major order. Returns
// false, leaving index all zeros, after the last position (and always for a
// shape without axes).
bool advance(std::vector<std::size_t>& index, const Shape& shape);

// The common shape two operands are broadcast to (the NumPy rule):
//   - the shapes are lined up at their LAST axis; the shorter one is treated
//     as if it had extra leading axes of extent 1
//   - in every position the two extents must be equal, or one of them must
//     be 1; the result takes the other one
// Examples: (2,3) with (3) gives (2,3); (3,1) with (1,4) gives (3,4);
// (5,1,4) with (3,1) gives (5,3,4); a shape without axes broadcasts with
// anything.
// Throws std::invalid_argument when some position has two different extents
// neither of which is 1, e.g. (2,3) with (2).
Shape broadcast_shapes(const Shape& a, const Shape& b);

// Shape of a reduction of a tensor of shape `in` over the listed axes.
// With keepdims the reduced axes stay, with extent 1; without, they are
// removed and the remaining axes keep their order. `axes` may list the axes
// in any order; an empty list reduces nothing.
// Throws std::invalid_argument if an axis is >= in.size() or listed twice.
Shape reduced_shape(const Shape& in, const std::vector<std::size_t>& axes, bool keepdims);

