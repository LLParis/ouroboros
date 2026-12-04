#include "qlinear.hpp"

#include <algorithm>
#include <stdexcept>

std::vector<std::int8_t> qlinear_forward(const QLinear& layer, const std::vector<std::int8_t>& x) {
    if (layer.in == 0 || layer.out == 0 || layer.w.size() != layer.in * layer.out || layer.bias.size() != layer.out ||
        layer.mult.size() != layer.out) {
        throw std::invalid_argument("qlinear: inconsistent layer");
    }
    if (x.size() % layer.in != 0) throw std::invalid_argument("qlinear: input is not a whole number of rows");
    if (layer.act_min < -128 || layer.act_max > 127 || layer.act_min > layer.act_max) {
        throw std::invalid_argument("qlinear: bad activation range");
    }
    const std::size_t rows = x.size() / layer.in;
    std::vector<std::int8_t> y(rows * layer.out);
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < layer.out; ++c) {
            std::int64_t acc = layer.bias[c];
            for (std::size_t k = 0; k < layer.in; ++k) {
                const std::int64_t code = static_cast<std::int64_t>(x[r * layer.in + k]) - layer.in_zero;
                acc += code * layer.w[c * layer.in + k];
            }
            const std::int64_t scaled = static_cast<std::int64_t>(layer.out_zero) + rescale(acc, layer.mult[c]);
            const std::int64_t limited = std::clamp<std::int64_t>(scaled, layer.act_min, layer.act_max);
            y[r * layer.out + c] = static_cast<std::int8_t>(limited);
        }
    }
    return y;
}
