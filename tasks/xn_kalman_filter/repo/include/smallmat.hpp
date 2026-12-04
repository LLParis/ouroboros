#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

// A small dense matrix of doubles in row-major order. A column vector is a
// matrix with one column. This file is complete and correct; it is not part
// of the repair.
struct Matrix {
    std::size_t rows = 0, cols = 0;
    std::vector<double> a;

    Matrix() = default;
    Matrix(std::size_t r, std::size_t c) : rows(r), cols(c), a(r * c, 0.0) {}

    // Builds a matrix from its entries listed row by row.
    static Matrix of(std::size_t r, std::size_t c, std::vector<double> values) {
        if (values.size() != r * c) throw std::invalid_argument("Matrix::of: wrong number of values");
        Matrix m;
        m.rows = r;
        m.cols = c;
        m.a = std::move(values);
        return m;
    }

    double& at(std::size_t i, std::size_t j) { return a[i * cols + j]; }
    double at(std::size_t i, std::size_t j) const { return a[i * cols + j]; }
};

inline Matrix identity(std::size_t n) {
    Matrix m(n, n);
    for (std::size_t i = 0; i < n; ++i) m.at(i, i) = 1.0;
    return m;
}

// A * B. Throws std::invalid_argument unless A.cols == B.rows.
inline Matrix mat_mul(const Matrix& A, const Matrix& B) {
    if (A.cols != B.rows) throw std::invalid_argument("mat_mul: shape mismatch");
    Matrix C(A.rows, B.cols);
    for (std::size_t i = 0; i < A.rows; ++i)
        for (std::size_t k = 0; k < A.cols; ++k)
            for (std::size_t j = 0; j < B.cols; ++j) C.at(i, j) += A.at(i, k) * B.at(k, j);
    return C;
}

// A + B and A - B. Throw std::invalid_argument on a shape mismatch.
inline Matrix mat_add(const Matrix& A, const Matrix& B) {
    if (A.rows != B.rows || A.cols != B.cols) throw std::invalid_argument("mat_add: shape mismatch");
    Matrix C = A;
    for (std::size_t e = 0; e < C.a.size(); ++e) C.a[e] += B.a[e];
    return C;
}

inline Matrix mat_sub(const Matrix& A, const Matrix& B) {
    if (A.rows != B.rows || A.cols != B.cols) throw std::invalid_argument("mat_sub: shape mismatch");
    Matrix C = A;
    for (std::size_t e = 0; e < C.a.size(); ++e) C.a[e] -= B.a[e];
    return C;
}

inline Matrix transposed(const Matrix& A) {
    Matrix T(A.cols, A.rows);
    for (std::size_t i = 0; i < A.rows; ++i)
        for (std::size_t j = 0; j < A.cols; ++j) T.at(j, i) = A.at(i, j);
    return T;
}

