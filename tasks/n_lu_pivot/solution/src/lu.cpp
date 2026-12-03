#include "lu.hpp"

#include <cmath>
#include <stdexcept>

Lu::Lu(Matrix a) : m_(std::move(a)), perm_(m_.n) {
    const std::size_t n = m_.n;
    double largest = 0.0;
    for (double v : m_.a) largest = std::fmax(largest, std::fabs(v));
    const double limit = 1e-13 * largest;
    for (std::size_t i = 0; i < n; ++i) perm_[i] = i;
    for (std::size_t k = 0; k < n; ++k) {
        std::size_t p = k;
        for (std::size_t i = k + 1; i < n; ++i) {
            if (std::fabs(m_(i, k)) > std::fabs(m_(p, k))) p = i;
        }
        if (std::fabs(m_(p, k)) <= limit) throw std::domain_error("singular matrix");
        if (p != k) {
            std::swap(perm_[k], perm_[p]);
            sign_ = -sign_;
            for (std::size_t j = 0; j < n; ++j) std::swap(m_(k, j), m_(p, j));
        }
        for (std::size_t i = k + 1; i < n; ++i) {
            const double w = m_(i, k) / m_(k, k);
            m_(i, k) = w;
            for (std::size_t j = k + 1; j < n; ++j) m_(i, j) -= w * m_(k, j);
        }
    }
}

double Lu::l(std::size_t i, std::size_t j) const { return i == j ? 1.0 : (j < i ? m_(i, j) : 0.0); }

double Lu::u(std::size_t i, std::size_t j) const { return j >= i ? m_(i, j) : 0.0; }

std::vector<double> Lu::solve(const std::vector<double>& b) const {
    const std::size_t n = m_.n;
    if (b.size() != n) throw std::invalid_argument("b has the wrong length");
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = b[perm_[i]];
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < i; ++j) x[i] -= m_(i, j) * x[j];
    }
    for (std::size_t i = n; i-- > 0;) {
        for (std::size_t j = i + 1; j < n; ++j) x[i] -= m_(i, j) * x[j];
        x[i] /= m_(i, i);
    }
    return x;
}

double Lu::determinant() const {
    double det = sign_;
    for (std::size_t i = 0; i < m_.n; ++i) det *= m_(i, i);
    return det;
}
