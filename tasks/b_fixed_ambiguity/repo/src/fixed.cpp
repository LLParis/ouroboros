#include "fixed.hpp"

#include <cmath>

Fixed::Fixed(double value) : raw_(std::llround(value * static_cast<double>(kScale))) {}

static std::int64_t rounded_div(__int128 n, __int128 d) {
    const bool negative = (n < 0) != (d < 0);
    const __int128 un = n < 0 ? -n : n;
    const __int128 ud = d < 0 ? -d : d;
    const __int128 q = (un + ud / 2) / ud;
    return static_cast<std::int64_t>(negative ? -q : q);
}

Fixed operator*(Fixed a, Fixed b) {
    return Fixed::from_raw(rounded_div(static_cast<__int128>(a.raw_) * b.raw_, Fixed::kScale));
}

Fixed operator/(Fixed a, Fixed b) {
    return Fixed::from_raw(rounded_div(static_cast<__int128>(a.raw_) * Fixed::kScale, b.raw_));
}
