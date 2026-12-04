#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "fixedpoint.hpp"

// An integer-only fully connected layer.
//   w     out x in weight codes, row-major; weights have zero point 0
//   bias  one int32 per output channel
//   mult  one multiplier per output channel (channels have their own scale)
struct QLinear {
    std::size_t in = 0, out = 0;
    std::vector<std::int8_t> w;
    std::vector<std::int32_t> bias;
    std::vector<QMult> mult;
    int in_zero = 0, out_zero = 0;
    int act_min = -128, act_max = 127;
};

// Applies the layer to every row of x (x holds rows * in codes, row-major)
// and returns rows * out codes. For one row and output channel c:
//   acc = bias[c] + sum over k of (x[k] - in_zero) * w[c][k]
//   y[c] = out_zero + rescale(acc, mult[c]), then limited to
//          [act_min, act_max]
// The limit applies to the final code, after the zero point was added.
// Throws std::invalid_argument if the layer's vectors do not match in and
// out, if x is not a whole number of rows, or unless
// -128 <= act_min <= act_max <= 127.
std::vector<std::int8_t> qlinear_forward(const QLinear& layer, const std::vector<std::int8_t>& x);
