#include "qbuild.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

void check_quant(ActQuant q) {
    if (!(q.scale > 0.0) || !std::isfinite(q.scale)) throw std::invalid_argument("scale must be positive");
    if (q.zero < -128 || q.zero > 127) throw std::invalid_argument("zero point out of range");
}

}  // namespace

std::int8_t quantize_value(double real, ActQuant q) {
    check_quant(q);
    if (std::isnan(real)) throw std::invalid_argument("cannot quantize NaN");
    const double code = std::round(real / q.scale) + q.zero;
    return static_cast<std::int8_t>(std::clamp(code, -128.0, 127.0));
}

double dequantize_value(std::int8_t code, ActQuant q) {
    check_quant(q);
    return q.scale * (static_cast<int>(code) - q.zero);
}

QLinear build_qlinear(const FloatLinear& f, ActQuant input, ActQuant output, bool relu) {
    check_quant(input);
    check_quant(output);
    if (f.in == 0 || f.out == 0 || f.w.size() != f.in * f.out || f.b.size() != f.out) {
        throw std::invalid_argument("build: inconsistent float layer");
    }
    QLinear layer;
    layer.in = f.in;
    layer.out = f.out;
    layer.w.resize(f.w.size());
    layer.bias.resize(f.out);
    layer.mult.resize(f.out);
    layer.in_zero = input.zero;
    layer.out_zero = output.zero;
    layer.act_min = relu ? output.zero : -128;
    layer.act_max = 127;
    for (std::size_t c = 0; c < f.out; ++c) {
        double peak = 0.0;
        for (std::size_t k = 0; k < f.in; ++k) peak = std::max(peak, std::fabs(f.w[c * f.in + k]));
        const double s = peak > 0.0 ? peak / 127.0 : 1.0;
        for (std::size_t k = 0; k < f.in; ++k) {
            const double code = std::round(f.w[c * f.in + k] / s);
            layer.w[c * f.in + k] = static_cast<std::int8_t>(std::clamp(code, -127.0, 127.0));
        }
        layer.bias[c] = round_to_int32(f.b[c] / (input.scale * s));
        layer.mult[c] = quantize_multiplier((input.scale * s) / output.scale);
    }
    return layer;
}
