#pragma once
#include "grid_ops.hpp"

// Full-weighting restriction from a grid with n >= 3 points to the next
// coarser grid: coarse value i is the average, with weights 1/4, 1/2, 1/4,
// of the fine values at the fine point it lies on and that point's two
// neighbours.
Vec restrict_full(const Vec& fine);

// Linear interpolation from a grid to the next finer one (2 n + 1 points):
// a fine point that lies on a coarse point takes its value; a fine point
// between two coarse points takes the mean of the two, where a boundary of
// the domain counts as a coarse point with value 0.
// With these two definitions, prolongation is twice the transpose of
// restriction.
Vec prolong_linear(const Vec& coarse);
