#include "tridiag.hpp"

std::vector<double> multiply(const Tridiag& t, const std::vector<double>& x) {
    const std::size_t n = x.size();
    std::vector<double> y(n);
    for (std::size_t i = 0; i < n; ++i) {
        y[i] = t.diag[i] * x[i];
        if (i > 0) y[i] += t.lower[i] * x[i - 1];
        if (i + 1 < n) y[i] += t.upper[i] * x[i + 1];
    }
    return y;
}

std::vector<double> solve(const Tridiag& t, std::vector<double> rhs) {
    const std::size_t n = t.diag.size();
    std::vector<double> d = t.diag;
    for (std::size_t i = 1; i < n; ++i) {
        const double w = t.lower[i] / d[i - 1];
        d[i] -= w * t.upper[i - 1];
        rhs[i] -= w * rhs[i - 1];
    }
    rhs[n - 1] /= d[n - 1];
    for (std::size_t i = n - 1; i-- > 0;) {
        rhs[i] = (rhs[i] - t.upper[i] * rhs[i + 1]) / d[i];
    }
    return rhs;
}
