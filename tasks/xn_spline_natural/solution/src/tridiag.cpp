#include "tridiag.hpp"

#include <cstddef>
#include <stdexcept>

std::vector<double> solve_tridiagonal(const std::vector<double>& lower, const std::vector<double>& diag,
                                      const std::vector<double>& upper, const std::vector<double>& rhs) {
    const std::size_t n = diag.size();
    if (n == 0 || lower.size() != n || upper.size() != n || rhs.size() != n)
        throw std::invalid_argument("solve_tridiagonal: sizes");
    // Eliminate the lower diagonal; c and d are the scaled upper diagonal and
    // right-hand side of the resulting bidiagonal system.
    std::vector<double> c(n, 0.0), d(n, 0.0);
    double pivot = diag[0];
    if (pivot == 0.0) throw std::domain_error("solve_tridiagonal: zero pivot");
    c[0] = upper[0] / pivot;
    d[0] = rhs[0] / pivot;
    for (std::size_t i = 1; i < n; ++i) {
        pivot = diag[i] - lower[i] * c[i - 1];
        if (pivot == 0.0) throw std::domain_error("solve_tridiagonal: zero pivot");
        c[i] = upper[i] / pivot;
        d[i] = (rhs[i] - lower[i] * d[i - 1]) / pivot;
    }
    std::vector<double> x(n);
    x[n - 1] = d[n - 1];
    for (std::size_t i = n - 1; i-- > 0;) x[i] = d[i] - c[i] * x[i + 1];
    return x;
}

