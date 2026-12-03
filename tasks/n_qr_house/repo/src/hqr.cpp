#include "hqr.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

HouseQr::HouseQr(Dense a) : qr_(std::move(a)), tau_(qr_.cols, 0.0) {
    const std::size_t m = qr_.rows, n = qr_.cols;
    if (n == 0 || m < n || qr_.a.size() != m * n) throw std::invalid_argument("need rows >= cols >= 1");
    for (std::size_t k = 0; k < n; ++k) {
        double norm = 0.0;
        for (std::size_t i = k; i < m; ++i) norm += qr_(i, k) * qr_(i, k);
        norm = std::sqrt(norm);
        const double head = qr_(k, k);
        const double sign = (head > 0.0) - (head < 0.0);
        const double diag = -sign * norm;
        // The reflector vector is x - diag * e_0, scaled so its first entry is 1.
        const double pivot = head - diag;
        for (std::size_t i = k + 1; i < m; ++i) qr_(i, k) /= pivot;
        tau_[k] = -pivot / diag;
        qr_(k, k) = diag;
        for (std::size_t j = k + 1; j < n; ++j) {
            double dot = qr_(k, j);
            for (std::size_t i = k + 1; i < m; ++i) dot += qr_(i, k) * qr_(i, j);
            dot *= tau_[k];
            qr_(k, j) -= dot;
            for (std::size_t i = k + 1; i < m; ++i) qr_(i, j) -= dot * qr_(i, k);
        }
    }
}

double HouseQr::r(std::size_t i, std::size_t j) const { return i <= j ? qr_(i, j) : 0.0; }

std::vector<double> HouseQr::apply_qt(std::vector<double> b) const {
    const std::size_t m = qr_.rows, n = qr_.cols;
    if (b.size() != m) throw std::invalid_argument("vector has the wrong length");
    for (std::size_t k = 0; k < n; ++k) {
        double dot = b[k];
        for (std::size_t i = k + 1; i < n; ++i) dot += qr_(i, k) * b[i];
        dot *= tau_[k];
        b[k] -= dot;
        for (std::size_t i = k + 1; i < n; ++i) b[i] -= dot * qr_(i, k);
    }
    return b;
}

std::vector<double> HouseQr::apply_q(std::vector<double> b) const {
    const std::size_t m = qr_.rows, n = qr_.cols;
    if (b.size() != m) throw std::invalid_argument("vector has the wrong length");
    for (std::size_t k = 0; k < n; ++k) {
        double dot = b[k];
        for (std::size_t i = k + 1; i < m; ++i) dot += qr_(i, k) * b[i];
        dot *= tau_[k];
        b[k] -= dot;
        for (std::size_t i = k + 1; i < m; ++i) b[i] -= dot * qr_(i, k);
    }
    return b;
}

std::size_t HouseQr::rank(double tol) const {
    std::size_t count = 0;
    for (std::size_t k = 0; k < qr_.cols; ++k) {
        if (std::fabs(qr_(k, k)) > tol) ++count;
    }
    return count;
}

std::vector<double> HouseQr::solve(const std::vector<double>& b) const {
    const std::size_t n = qr_.cols;
    if (b.size() != qr_.rows) throw std::invalid_argument("b has the wrong length");
    if (rank() < n) throw std::domain_error("matrix is rank deficient");
    const std::vector<double> y = apply_qt(b);
    std::vector<double> x(n);
    for (std::size_t i = n; i-- > 0;) {
        double sum = y[i];
        for (std::size_t j = i + 1; j < n; ++j) sum -= qr_(i, j) * x[j];
        x[i] = sum / qr_(i, i);
    }
    return x;
}
