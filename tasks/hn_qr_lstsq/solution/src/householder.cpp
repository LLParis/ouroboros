#include "householder.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

void reflect(const QRFactor& F, std::size_t k, Matrix& B) {
    if (F.beta[k] == 0.0) return;
    for (std::size_t j = 0; j < B.cols; ++j) {
        double s = 0.0;
        for (std::size_t i = k; i < F.m; ++i) s += F.V.at(i, k) * B.at(i, j);
        s *= F.beta[k];
        for (std::size_t i = k; i < F.m; ++i) B.at(i, j) -= s * F.V.at(i, k);
    }
}

}  // namespace

QRFactor qr_factor(const Matrix& A) {
    if (A.rows == 0 || A.cols == 0 || A.cols > A.rows) throw std::invalid_argument("qr_factor: need m >= n >= 1");
    for (double v : A.a)
        if (!std::isfinite(v)) throw std::invalid_argument("qr_factor: entries must be finite");
    const std::size_t m = A.rows, n = A.cols;
    QRFactor F;
    F.m = m;
    F.n = n;
    F.V = Matrix(m, n);
    F.beta.assign(n, 0.0);
    F.R = Matrix(n, n);
    Matrix W = A;
    for (std::size_t k = 0; k < n; ++k) {
        double scale = 0.0;
        for (std::size_t i = k; i < m; ++i) scale = std::max(scale, std::fabs(W.at(i, k)));
        if (scale == 0.0) continue;  // nothing to eliminate; the reflector is the identity
        double ss = 0.0;
        for (std::size_t i = k; i < m; ++i) {
            const double t = W.at(i, k) / scale;
            F.V.at(i, k) = t;
            ss += t * t;
        }
        const double norm = std::sqrt(ss);
        const double alpha = F.V.at(k, k) >= 0.0 ? -norm : norm;
        F.V.at(k, k) -= alpha;
        double vv = 0.0;
        for (std::size_t i = k; i < m; ++i) vv += F.V.at(i, k) * F.V.at(i, k);
        F.beta[k] = 2.0 / vv;
        W.at(k, k) = alpha * scale;
        for (std::size_t i = k + 1; i < m; ++i) W.at(i, k) = 0.0;
        for (std::size_t j = k + 1; j < n; ++j) {
            double s = 0.0;
            for (std::size_t i = k; i < m; ++i) s += F.V.at(i, k) * W.at(i, j);
            s *= F.beta[k];
            for (std::size_t i = k; i < m; ++i) W.at(i, j) -= s * F.V.at(i, k);
        }
    }
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i; j < n; ++j) F.R.at(i, j) = W.at(i, j);
    return F;
}

Matrix r_factor(const QRFactor& F) { return F.R; }

Matrix apply_qt(const QRFactor& F, const Matrix& B) {
    if (B.rows != F.m) throw std::invalid_argument("apply_qt: B has the wrong number of rows");
    Matrix out = B;
    for (std::size_t k = 0; k < F.n; ++k) reflect(F, k, out);
    return out;
}

Matrix apply_q(const QRFactor& F, const Matrix& B) {
    if (B.rows != F.m) throw std::invalid_argument("apply_q: B has the wrong number of rows");
    Matrix out = B;
    for (std::size_t k = F.n; k-- > 0;) reflect(F, k, out);
    return out;
}

Matrix thin_q(const QRFactor& F) {
    Matrix E(F.m, F.n);
    for (std::size_t j = 0; j < F.n; ++j) E.at(j, j) = 1.0;
    return apply_q(F, E);
}

