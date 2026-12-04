#pragma once
#include <cstddef>
#include <functional>
#include <vector>

#include "dual.hpp"

// A map from n inputs to m outputs, written with Dual arithmetic.
using DualFn = std::function<std::vector<Dual>(const std::vector<Dual>&)>;

struct Jacobian {
    std::size_t m = 0;      // number of outputs
    std::size_t n = 0;      // number of inputs
    std::vector<double> f;  // the m output values at x
    std::vector<double> J;  // m * n entries, row-major: one ROW per output
    // d f_i / d x_j
    double at(std::size_t i, std::size_t j) const { return J[i * n + j]; }
};

// Evaluates f at x and returns its values and its Jacobian matrix
// J(i, j) = d f_i / d x_j. m and n need not be equal. An output that is a
// constant (see convention (1) in dual.hpp) has a row of zeros.
//
// Throws std::invalid_argument if x is empty, if f returns no outputs, or if
// an output has a non-empty gradient whose size is not n.
Jacobian jacobian(const DualFn& f, const std::vector<double>& x);

