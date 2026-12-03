#pragma once
#include <cstddef>
#include <utility>
#include <vector>

// Dense matrix in row-major order; rows and cols may differ.
struct Dense {
    std::size_t rows, cols;
    std::vector<double> a;
    Dense(std::size_t r, std::size_t c) : rows(r), cols(c), a(r * c, 0.0) {}
    Dense(std::size_t r, std::size_t c, std::vector<double> values) : rows(r), cols(c), a(std::move(values)) {}
    double& operator()(std::size_t i, std::size_t j) { return a[i * cols + j]; }
    double operator()(std::size_t i, std::size_t j) const { return a[i * cols + j]; }
};

// Householder QR of an m x n matrix with m >= n >= 1: A = Q R, where Q is an
// m x m orthogonal matrix and R is m x n and zero below its diagonal.
//
// Q is the product H_0 H_1 ... H_(n-1) of the reflectors
// H_k = I - tau_k v_k v_k^T. Step k looks at x, the part of column k on and
// below the diagonal (rows k to m - 1) after the earlier reflectors have been
// applied to it:
//   - If every entry of x below its first one is zero, the step does nothing:
//     tau_k = 0 and R(k, k) = x[0]. This includes a column that is all zero.
//   - Otherwise R(k, k) = -sign(x[0]) * ||x||, where sign(0) counts as +1.
//     Giving R(k, k) the sign opposite to x[0] keeps the reflector free of
//     cancellation.
class HouseQr {
public:
    // Throws std::invalid_argument unless rows >= cols >= 1 and a holds
    // rows * cols values.
    explicit HouseQr(Dense a);

    std::size_t rows() const { return qr_.rows; }
    std::size_t cols() const { return qr_.cols; }

    // Entry (i, j) of R for i < rows and j < cols; zero below the diagonal.
    double r(std::size_t i, std::size_t j) const;

    // Q^T b and Q b for a vector b of length rows; each undoes the other.
    // Both throw std::invalid_argument for any other length.
    std::vector<double> apply_qt(std::vector<double> b) const;
    std::vector<double> apply_q(std::vector<double> b) const;

    // The number of diagonal entries of R with
    //   |R(k, k)| > tol * (largest |R(j, j)| over all j).
    // The test is relative, so the rank does not change when A is multiplied
    // by a nonzero constant. A zero matrix has rank 0.
    std::size_t rank(double tol = 1e-12) const;

    // The x of length cols that minimizes the 2-norm of A x - b. Throws
    // std::invalid_argument if b does not have length rows, and
    // std::domain_error if rank() < cols.
    std::vector<double> solve(const std::vector<double>& b) const;

private:
    Dense qr_;  // R on and above the diagonal, the reflector tails below it
    std::vector<double> tau_;
};
