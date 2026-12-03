#pragma once
#include <cstdint>
#include <vector>

// Affine int8 quantization of a float tensor, with one scale and one zero
// point for the whole tensor:
//   real value = scale * (code - zero_point),   code in [-128, 127]
struct QuantParams {
    double scale;    // a finite number > 0
    int zero_point;  // in [-128, 127]
};

// Rounds to the nearest integer. A value exactly halfway between two integers
// goes to the even one: 0.5 -> 0, 1.5 -> 2, 2.5 -> 2, -0.5 -> 0, -1.5 -> -2.
// The result is returned as a double, so every finite input is allowed.
double round_half_even(double x);

// Parameters that cover the real interval [lo, hi]. The interval is first
// widened to contain 0, so that the real value 0 always has an exact code:
//   lo = min(lo, 0), hi = max(hi, 0)
//   scale = (hi - lo) / 255
//   zero_point = round_half_even(-128 - lo / scale), clamped to [-128, 127]
// If the widened interval is the single point 0, the result is scale 1 and
// zero point 0. Throws std::invalid_argument if lo > hi or if either bound is
// not finite.
QuantParams choose_params(double lo, double hi);

// code = clamp(round_half_even(x / scale) + zero_point, -128, 127)
// The zero point is added first and the sum is clamped, so the result
// saturates: anything beyond either end, +infinity and -infinity included,
// becomes 127 or -128. Throws std::invalid_argument if an entry of x is NaN.
std::vector<std::int8_t> quantize(const std::vector<double>& x, const QuantParams& qp);

// real = scale * (code - zero_point), for every code and every zero point in
// range; code - zero_point can be anything from -255 to 255.
std::vector<double> dequantize(const std::vector<std::int8_t>& codes, const QuantParams& qp);

// quantize and dequantize throw std::invalid_argument if scale is not a
// finite positive number or zero_point is outside [-128, 127].
