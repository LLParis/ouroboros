#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "qlinear.hpp"

// Quantization of one activation tensor (see fixedpoint.hpp).
struct ActQuant {
    double scale;  // > 0
    int zero;      // in [-128, 127]
};

// The code whose real value is nearest to `real`: the nearest integer to
// real / scale, plus zero, limited to [-128, 127].
std::int8_t quantize_value(double real, ActQuant q);

double dequantize_value(std::int8_t code, ActQuant q);

// A float layer y = W x + b; w is out x in, row-major.
struct FloatLinear {
    std::size_t in = 0, out = 0;
    std::vector<double> w, b;
};

// Converts a float layer into an integer layer whose input codes use `input`
// and whose output codes use `output`. All arithmetic below is in double,
// evaluated exactly as written.
//   * Each output channel c gets its own symmetric weight scale
//       s_c = (largest |w| in row c) / 127,   or 1 if the row is all zeros.
//     Its weight codes are the nearest integers to w / s_c.
//   * bias[c] = round_to_int32(b[c] / (input.scale * s_c)): the bias is
//     stored in units of the accumulator, whose scale is input.scale * s_c.
//   * mult[c] = quantize_multiplier((input.scale * s_c) / output.scale).
//   * in_zero and out_zero are the zero points of input and output.
//   * With relu the layer must never produce a code below the code of real
//     zero: act_min = output.zero. Without it act_min = -128. act_max = 127.
// Throws std::invalid_argument if w or b has the wrong size, or a scale is
// not positive, or a zero point is outside [-128, 127].
QLinear build_qlinear(const FloatLinear& f, ActQuant input, ActQuant output, bool relu);
