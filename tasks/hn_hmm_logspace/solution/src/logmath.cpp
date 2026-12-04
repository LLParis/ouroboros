#include "logmath.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

double log_sum_exp(const double* v, std::size_t n) {
    const double ninf = -std::numeric_limits<double>::infinity();
    double top = ninf;
    for (std::size_t i = 0; i < n; ++i) top = std::max(top, v[i]);
    if (top == ninf) return ninf;
    double acc = 0.0;
    for (std::size_t i = 0; i < n; ++i) acc += std::exp(v[i] - top);
    return top + std::log(acc);
}
