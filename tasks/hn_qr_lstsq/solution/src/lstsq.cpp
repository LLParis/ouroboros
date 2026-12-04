#include "lstsq.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "householder.hpp"

namespace {

// Euclidean length without overflow or underflow in the squares.
double length(const std::vector<double>& v) {
    double scale = 0.0;
    for (double x : v) scale = std::max(scale, std::fabs(x));
    if (scale == 0.0) return 0.0;
    double ss = 0.0;
    for (double x : v) ss += (x / scale) * (x / scale);
    return scale * std::sqrt(ss);
}

}  // namespace

LstsqResult lstsq(const Matrix& A, const std::vector<double>& b) {
    const QRFactor F = qr_factor(A);
    const std::size_t m = F.m, n = F.n;
    if (b.size() != m) throw std::invalid_argument("lstsq: b has the wrong size");
    for (double v : b)
        if (!std::isfinite(v)) throw std::invalid_argument("lstsq: b must be finite");
    for (std::size_t k = 0; k < n; ++k) {
        std::vector<double> col(m);
        for (std::size_t i = 0; i < m; ++i) col[i] = A.at(i, k);
        if (!(std::fabs(F.R.at(k, k)) > 1e-10 * length(col))) throw std::domain_error("lstsq: matrix is rank deficient");
    }

    const Matrix c = apply_qt(F, column_of(b));
    LstsqResult out;
    out.x.assign(n, 0.0);
    for (std::size_t i = n; i-- > 0;) {
        double s = c.at(i, 0);
        for (std::size_t j = i + 1; j < n; ++j) s -= F.R.at(i, j) * out.x[j];
        out.x[i] = s / F.R.at(i, i);
    }
    out.residual.assign(m, 0.0);
    for (std::size_t i = 0; i < m; ++i) {
        double s = 0.0;
        for (std::size_t j = 0; j < n; ++j) s += A.at(i, j) * out.x[j];
        out.residual[i] = b[i] - s;
    }
    out.residual_norm = length(out.residual);
    return out;
}
