#pragma once
#include <cstddef>
#include <utility>
#include <vector>

// Dense square matrix in row-major order.
struct Matrix {
    std::size_t n;
    std::vector<double> a;
    explicit Matrix(std::size_t size) : n(size), a(size * size, 0.0) {}
    Matrix(std::size_t size, std::vector<double> values) : n(size), a(std::move(values)) {}
    double& operator()(std::size_t r, std::size_t c) { return a[r * n + c]; }
    double operator()(std::size_t r, std::size_t c) const { return a[r * n + c]; }
};

// The factorization P A = L U with partial pivoting: at each elimination step
// the pivot is an entry of largest magnitude in the current column, on or below
// the diagonal.
class Lu {
public:
    // Throws std::domain_error when A is singular, meaning a pivot's magnitude is
    // at most 1e-13 times the largest magnitude anywhere in A. Because the test is
    // relative, the outcome does not depend on the overall scale of A.
    explicit Lu(Matrix a);

    // Row i of P A is row perm()[i] of A.
    const std::vector<std::size_t>& perm() const { return perm_; }

    // Entries of the factors. L has a unit diagonal and zeros above it; U has
    // zeros below its diagonal.
    double l(std::size_t i, std::size_t j) const;
    double u(std::size_t i, std::size_t j) const;

    // Solves A x = b. Throws std::invalid_argument if b has the wrong length.
    std::vector<double> solve(const std::vector<double>& b) const;

    double determinant() const;

private:
    Matrix m_;
    std::vector<std::size_t> perm_;
    double sign_ = 1.0;
};
