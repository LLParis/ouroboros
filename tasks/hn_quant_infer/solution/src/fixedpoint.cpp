#include "fixedpoint.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

QMult quantize_multiplier(double m) {
    if (!(m >= 0.0) || !std::isfinite(m)) throw std::invalid_argument("multiplier must be finite and not negative");
    if (m == 0.0) return {0, 0};
    int exponent = 0;
    const double frac = std::frexp(m, &exponent);
    std::int64_t q = std::llround(frac * 2147483648.0);
    if (q == (std::int64_t{1} << 31)) {
        q /= 2;
        ++exponent;
    }
    return {static_cast<std::int32_t>(q), exponent};
}

std::int32_t rescale(std::int64_t x, QMult m) {
    if (m.shift < -31 || m.shift > 30) throw std::invalid_argument("shift out of range");
    const int s = 31 - m.shift;
    const __int128 prod = static_cast<__int128>(x) * m.q;
    const __int128 half = static_cast<__int128>(1) << (s - 1);
    const __int128 rounded = prod >= 0 ? (prod + half) >> s : -((-prod + half) >> s);
    if (rounded > std::numeric_limits<std::int32_t>::max()) return std::numeric_limits<std::int32_t>::max();
    if (rounded < std::numeric_limits<std::int32_t>::min()) return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(rounded);
}

std::int32_t round_to_int32(double v) {
    if (std::isnan(v)) throw std::invalid_argument("cannot round NaN");
    const double r = std::round(v);
    if (r >= 2147483647.0) return std::numeric_limits<std::int32_t>::max();
    if (r <= -2147483648.0) return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(r);
}
