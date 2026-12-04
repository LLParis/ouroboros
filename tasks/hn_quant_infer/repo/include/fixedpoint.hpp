#pragma once
#include <cstdint>

// Conventions shared by the whole quantized inference path
// --------------------------------------------------------
// * "Nearest integer" always means round half AWAY from zero: 2.5 -> 3,
//   -2.5 -> -3, for every sign and in every file.
// * A result that does not fit its integer type saturates to the nearest end
//   of that type's range; nothing ever wraps around.
// * An activation code c with parameters (scale, zero) stands for the real
//   value scale * (c - zero). Codes are int8.
// * Invalid arguments throw std::invalid_argument.

// A positive real multiplier in fixed point: the value is q * 2^(shift - 31).
struct QMult {
    std::int32_t q;
    int shift;
};

// The fixed-point form of m. For m > 0 the result is normalized:
// 2^30 <= q < 2^31, and q is the nearest integer to m * 2^(31 - shift) for
// the shift that makes this possible, so the stored value differs from m by
// at most m * 2^-31. For m == 0 the result is {0, 0}.
// Throws std::invalid_argument if m is negative or not finite.
QMult quantize_multiplier(double m);

// The nearest integer to the exact product x * q * 2^(shift - 31), saturated
// to int32. Exact for every int64 x and every normalized multiplier; no
// intermediate result may overflow or lose bits.
// Throws std::invalid_argument unless -31 <= shift <= 30.
std::int32_t rescale(std::int64_t x, QMult m);

// The nearest integer to v, saturated to int32 (+-infinity saturate too).
// Throws std::invalid_argument if v is NaN.
std::int32_t round_to_int32(double v);
