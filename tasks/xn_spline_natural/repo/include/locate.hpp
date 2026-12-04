#pragma once
#include <cstddef>
#include <vector>

// Finds the segment of a knot sequence x[0] < x[1] < ... < x[n - 1], n >= 2,
// that is used for the argument t. Segment i spans x[i] .. x[i + 1], so the
// valid results are 0 .. n - 2. The result is
//
//   - the largest i <= n - 2 with x[i] <= t, if there is one: an argument
//     that equals an interior knot belongs to the segment that STARTS there,
//     and every t >= x[n - 2], including the last knot and anything beyond
//     it, belongs to the last segment;
//   - 0 for t < x[0].
//
// Throws std::invalid_argument if there are fewer than two knots.
std::size_t locate(const std::vector<double>& x, double t);

