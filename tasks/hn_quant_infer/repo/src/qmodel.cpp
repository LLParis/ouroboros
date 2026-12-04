#include "qmodel.hpp"

#include <stdexcept>

QuantMlp build_mlp(const FloatLinear& f1, const FloatLinear& f2, ActQuant in_q, ActQuant hid_q, ActQuant out_q) {
    if (f1.out != f2.in) throw std::invalid_argument("mlp: layers do not chain");
    QuantMlp model;
    model.in_q = in_q;
    model.hid_q = hid_q;
    model.out_q = out_q;
    model.first = build_qlinear(f1, in_q, hid_q, true);
    model.second = build_qlinear(f2, hid_q, out_q, false);
    return model;
}

std::vector<double> run_mlp(const QuantMlp& model, const std::vector<double>& x) {
    std::vector<std::int8_t> codes(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) codes[i] = quantize_value(x[i], model.in_q);
    const std::vector<std::int8_t> out = qlinear_forward(model.second, qlinear_forward(model.first, codes));
    std::vector<double> y(out.size());
    for (std::size_t i = 0; i < out.size(); ++i) y[i] = dequantize_value(out[i], model.out_q);
    return y;
}

std::vector<double> run_float(const FloatLinear& f1, const FloatLinear& f2, const std::vector<double>& x) {
    if (f1.in == 0 || x.size() % f1.in != 0 || f1.out != f2.in) throw std::invalid_argument("mlp: bad input");
    const std::size_t rows = x.size() / f1.in;
    std::vector<double> y(rows * f2.out);
    for (std::size_t r = 0; r < rows; ++r) {
        std::vector<double> hidden(f1.out);
        for (std::size_t c = 0; c < f1.out; ++c) {
            double sum = f1.b[c];
            for (std::size_t k = 0; k < f1.in; ++k) sum += f1.w[c * f1.in + k] * x[r * f1.in + k];
            hidden[c] = sum > 0.0 ? sum : 0.0;
        }
        for (std::size_t c = 0; c < f2.out; ++c) {
            double sum = f2.b[c];
            for (std::size_t k = 0; k < f2.in; ++k) sum += f2.w[c * f2.in + k] * hidden[k];
            y[r * f2.out + c] = sum;
        }
    }
    return y;
}
