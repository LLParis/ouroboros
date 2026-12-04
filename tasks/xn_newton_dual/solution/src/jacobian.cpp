#include "jacobian.hpp"

#include <stdexcept>

Jacobian jacobian(const DualFn& f, const std::vector<double>& x) {
    if (x.empty()) throw std::invalid_argument("jacobian: no inputs");
    const std::size_t n = x.size();
    std::vector<Dual> seeded;
    seeded.reserve(n);
    for (std::size_t j = 0; j < n; ++j) seeded.push_back(variable(x[j], j, n));
    const std::vector<Dual> y = f(seeded);
    if (y.empty()) throw std::invalid_argument("jacobian: no outputs");
    Jacobian out;
    out.m = y.size();
    out.n = n;
    out.f.resize(out.m);
    out.J.assign(out.m * n, 0.0);
    for (std::size_t i = 0; i < out.m; ++i) {
        out.f[i] = y[i].val;
        if (y[i].grad.empty()) continue;  // a constant output
        if (y[i].grad.size() != n) throw std::invalid_argument("jacobian: gradient size");
        for (std::size_t j = 0; j < n; ++j) {
            out.J[i * n + j] = y[i].grad[j];
        }
    }
    return out;
}

