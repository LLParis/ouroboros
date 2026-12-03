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

double round_half_even(double x) { return std::round(x); }

QuantParams choose_params(double lo, double hi) {
    if (!std::isfinite(lo) || !std::isfinite(hi) || lo > hi) throw std::invalid_argument("bad interval");
    if (lo == hi) return {1.0, 0};
    const double scale = (hi - lo) / 255.0;
    const int zero_point = static_cast<int>(round_half_even(-128.0 - lo / scale));
    return {scale, zero_point};
}

std::vector<std::int8_t> quantize(const std::vector<double>& x, const QuantParams& qp) {
    check_params(qp);
    std::vector<std::int8_t> codes;
    codes.reserve(x.size());
    for (double v : x) {
        if (std::isnan(v)) throw std::invalid_argument("NaN cannot be quantized");
        const double steps = std::clamp(round_half_even(v / qp.scale), -127.0, 127.0);
        codes.push_back(static_cast<std::int8_t>(static_cast<int>(steps) + qp.zero_point));
    }
    return codes;
}

std::vector<double> dequantize(const std::vector<std::int8_t>& codes, const QuantParams& qp) {
    check_params(qp);
    std::vector<double> x;
    x.reserve(codes.size());
    for (std::int8_t code : codes) {
        const std::int8_t centred = static_cast<std::int8_t>(code - qp.zero_point);
        x.push_back(qp.scale * centred);
    }
    return x;
}
