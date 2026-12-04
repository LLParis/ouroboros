#include "vcycle.hpp"

#include <stdexcept>

#include "transfer.hpp"

Vec cycle(Vec u, const Vec& f, const CycleOptions& options) {
    const std::size_t n = f.size();
    if (!is_grid_size(n) || u.size() != n) throw std::invalid_argument("cycle: bad grid");
    if (options.gamma == 0) throw std::invalid_argument("cycle: gamma must be positive");
    if (n == 1) {
        const double h = 0.5;
        u[0] = f[0] * h * h / 2.0;
        return u;
    }
    jacobi(u, f, options.omega, options.pre);
    const Vec coarse_rhs = restrict_full(residual(u, f));
    Vec coarse_error(coarse_rhs.size(), 0.0);
    for (std::size_t g = 0; g < options.gamma; ++g) coarse_error = cycle(coarse_error, coarse_rhs, options);
    const Vec correction = prolong_linear(coarse_error);
    for (std::size_t i = 0; i < n; ++i) u[i] += correction[i];
    jacobi(u, f, options.omega, options.post);
    return u;
}

SolveResult solve(const Vec& f, const Vec& u0, double tol, std::size_t max_cycles, const CycleOptions& options) {
    if (!(tol >= 0.0)) throw std::invalid_argument("solve: tol must not be negative");
    if (!is_grid_size(f.size()) || u0.size() != f.size()) throw std::invalid_argument("solve: bad grid");
    if (options.gamma == 0) throw std::invalid_argument("solve: gamma must be positive");
    SolveResult out;
    out.u = u0;
    const double scale = max_norm(f);
    out.history.push_back(max_norm(residual(out.u, f)));
    while (true) {
        if (out.history.back() <= tol * scale) {
            out.converged = true;
            break;
        }
        if (out.cycles == max_cycles) break;
        out.u = cycle(out.u, f, options);
        ++out.cycles;
        out.history.push_back(max_norm(residual(out.u, f)));
    }
    return out;
}
