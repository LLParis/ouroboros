#include "cholesky.hpp"

#include <algorithm>
#include <cmath>

namespace {

void check_symmetric(const Matrix& A) {
    if (A.rows == 0 || A.rows != A.cols) throw std::invalid_argument("cholesky: matrix must be square");
    for (std::size_t i = 0; i < A.rows; ++i)
        for (std::size_t j = 0; j < i; ++j) {
            const double x = A.at(i, j), y = A.at(j, i);
            if (std::fabs(x - y) > 1e-9 * std::max({1.0, std::fabs(x), std::fabs(y)}))
                throw std::invalid_argument("cholesky: matrix must be symmetric");
        }
}

}  // namespace

Matrix cholesky(const Matrix& A) {
    check_symmetric(A);
    const std::size_t n = A.rows;
    Matrix L(n, n);
    for (std::size_t j = 0; j < n; ++j) {
        double d = A.at(j, j);
        for (std::size_t k = 0; k < j; ++k) d -= L.at(j, k) * L.at(j, k);
        if (!(d > 0.0)) throw std::domain_error("cholesky: matrix is not positive definite");
        L.at(j, j) = std::sqrt(d);
        for (std::size_t i = j + 1; i < n; ++i) {
            double s = A.at(i, j);
            for (std::size_t k = 0; k < j; ++k) s -= L.at(i, k) * L.at(j, k);
            L.at(i, j) = s / L.at(j, j);
        }
    }
    return L;
}

Matrix solve_spd(const Matrix& A, const Matrix& B) {
    const Matrix L = cholesky(A);
    const std::size_t n = A.rows;
    if (B.rows != n) throw std::invalid_argument("solve_spd: right-hand side has the wrong number of rows");
    Matrix X = B;
    for (std::size_t c = 0; c < B.cols; ++c) {
        // L y = b
        for (std::size_t i = 0; i < n; ++i) {
            double s = X.at(i, c);
            for (std::size_t k = 0; k < i; ++k) s -= L.at(i, k) * X.at(k, c);
            X.at(i, c) = s / L.at(i, i);
        }
        // transpose(L) x = y
        for (std::size_t i = n; i-- > 0;) {
            double s = X.at(i, c);
            for (std::size_t k = i + 1; k < n; ++k) s -= L.at(k, i) * X.at(k, c);
            X.at(i, c) = s / L.at(i, i);
        }
    }
    return X;
}

double logdet_spd(const Matrix& A) {
    const Matrix L = cholesky(A);
    double sum = 0.0;
    for (std::size_t i = 0; i < A.rows; ++i) sum += std::log(L.at(i, i));
    return 2.0 * sum;
}

