#include "grid_ops.hpp"

#include <cmath>
#include <stdexcept>

bool is_grid_size(std::size_t n) { return n >= 1 && ((n + 1) & n) == 0; }

Vec apply_poisson(const Vec& u) {
    const std::size_t n = u.size();
    if (!is_grid_size(n)) throw std::invalid_argument("not a grid size");
    const double h = 1.0 / static_cast<double>(n + 1);
    Vec out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double left = i > 0 ? u[i - 1] : 0.0;
        const double right = i + 1 < n ? u[i + 1] : 0.0;
        out[i] = (2.0 * u[i] - left - right) / (h * h);
    }
    return out;
}

Vec residual(const Vec& u, const Vec& f) {
    if (u.size() != f.size()) throw std::invalid_argument("size mismatch");
    Vec r = apply_poisson(u);
    for (std::size_t i = 0; i < r.size(); ++i) r[i] = r[i] - f[i];
    return r;
}

void jacobi(Vec& u, const Vec& f, double omega, std::size_t sweeps) {
    if (u.size() != f.size() || !is_grid_size(u.size())) throw std::invalid_argument("size mismatch");
    const double h = 1.0 / static_cast<double>(u.size() + 1);
    const double inv_diag = h * h / 2.0;
    for (std::size_t s = 0; s < sweeps; ++s) {
        const Vec r = residual(u, f);
        for (std::size_t i = 0; i < u.size(); ++i) u[i] += (2.0 / 3.0) * inv_diag * r[i];
    }
}

double max_norm(const Vec& v) {
    double top = 0.0;
    for (double x : v) top = std::fmax(top, std::fabs(x));
    return top;
}
