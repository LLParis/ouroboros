#include "quant8.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

void check_params(const QuantParams& qp) {
    if (!(qp.scale > 0.0) || !std::isfinite(qp.scale)) throw std::invalid_argument("scale must be positive and finite");
    if (qp.zero_point < -128 || qp.zero_point > 127) throw std::invalid_argument("zero point out of range");
}

}  // namespace

double round_half_even(double x) {
    const double below = std::floor(x);
    const double frac = x - below;
    if (frac > 0.5) return below + 1.0;
    if (frac < 0.5) return below;
    return std::fmod(below, 2.0) == 0.0 ? below : below + 1.0;
}

QuantParams choose_params(double lo, double hi) {
    if (!std::isfinite(lo) || !std::isfinite(hi) || lo > hi) throw std::invalid_argument("bad interval");
    lo = std::min(lo, 0.0);
    hi = std::max(hi, 0.0);
    if (lo == hi) return {1.0, 0};
    const double scale = (hi - lo) / 255.0;
    const double zero_point = std::clamp(round_half_even(-128.0 - lo / scale), -128.0, 127.0);
    return {scale, static_cast<int>(zero_point)};
}

std::vector<std::int8_t> quantize(const std::vector<double>& x, const QuantParams& qp) {
    check_params(qp);
    std::vector<std::int8_t> codes;
    codes.reserve(x.size());
    for (double v : x) {
        if (std::isnan(v)) throw std::invalid_argument("NaN cannot be quantized");
        const double code = std::clamp(round_half_even(v / qp.scale) + qp.zero_point, -128.0, 127.0);
        codes.push_back(static_cast<std::int8_t>(code));
    }
    return codes;
}

std::vector<double> dequantize(const std::vector<std::int8_t>& codes, const QuantParams& qp) {
    check_params(qp);
    std::vector<double> x;
    x.reserve(codes.size());
    for (std::int8_t code : codes) {
        const int centred = static_cast<int>(code) - qp.zero_point;
        x.push_back(qp.scale * centred);
    }
    return x;
}
