#pragma once
#include <vector>

#include "qbuild.hpp"

// A two-layer perceptron, y = W2 * relu(W1 * x + b1) + b2, in float and in
// its integer-only form.
struct QuantMlp {
    ActQuant in_q, hid_q, out_q;
    QLinear first, second;
};

QuantMlp build_mlp(const FloatLinear& f1, const FloatLinear& f2, ActQuant in_q, ActQuant hid_q, ActQuant out_q);

// Quantizes x, runs both integer layers and dequantizes the result. x holds
// a whole number of rows of f1.in values.
std::vector<double> run_mlp(const QuantMlp& model, const std::vector<double>& x);

// The same network in plain double arithmetic.
std::vector<double> run_float(const FloatLinear& f1, const FloatLinear& f2, const std::vector<double>& x);
