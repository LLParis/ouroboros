#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

// Dense matrix of doubles in row-major order: element (i, j) lives at
// a[i * cols + j]. This file is complete and correct; it is not part of the
// repair.
struct Mat {
    std::size_t rows = 0, cols = 0;
    std::vector<double> a;

    Mat() = default;
    Mat(std::size_t r, std::size_t c) : rows(r), cols(c), a(r * c, 0.0) {}

    // Builds a matrix from its entries listed row by row.
    static Mat of(std::size_t r, std::size_t c, std::vector<double> values) {
        if (values.size() != r * c) throw std::invalid_argument("Mat::of: wrong number of values");
        Mat m;
        m.rows = r;
        m.cols = c;
        m.a = std::move(values);
        return m;
    }

    double& at(std::size_t i, std::size_t j) { return a[i * cols + j]; }
    double at(std::size_t i, std::size_t j) const { return a[i * cols + j]; }
};

// A * B. Throws std::invalid_argument unless A.cols == B.rows.
inline Mat matmul(const Mat& A, const Mat& B) {
    if (A.cols != B.rows) throw std::invalid_argument("matmul: shape mismatch");
    Mat C(A.rows, B.cols);
    for (std::size_t i = 0; i < A.rows; ++i)
        for (std::size_t k = 0; k < A.cols; ++k) {
            const double aik = A.at(i, k);
            for (std::size_t j = 0; j < B.cols; ++j) C.at(i, j) += aik * B.at(k, j);
        }
    return C;
}

// transpose(A) * B. Throws std::invalid_argument unless A.rows == B.rows.
inline Mat matmul_tn(const Mat& A, const Mat& B) {
    if (A.rows != B.rows) throw std::invalid_argument("matmul_tn: shape mismatch");
    Mat C(A.cols, B.cols);
    for (std::size_t k = 0; k < A.rows; ++k)
        for (std::size_t i = 0; i < A.cols; ++i) {
            const double aki = A.at(k, i);
            for (std::size_t j = 0; j < B.cols; ++j) C.at(i, j) += aki * B.at(k, j);
        }
    return C;
}

// A * transpose(B). Throws std::invalid_argument unless A.cols == B.cols.
inline Mat matmul_nt(const Mat& A, const Mat& B) {
    if (A.cols != B.cols) throw std::invalid_argument("matmul_nt: shape mismatch");
    Mat C(A.rows, B.rows);
    for (std::size_t i = 0; i < A.rows; ++i)
        for (std::size_t j = 0; j < B.rows; ++j) {
            double sum = 0.0;
            for (std::size_t k = 0; k < A.cols; ++k) sum += A.at(i, k) * B.at(j, k);
            C.at(i, j) = sum;
        }
    return C;
}

// A + B, element by element. Throws std::invalid_argument on a shape mismatch.
inline Mat add(const Mat& A, const Mat& B) {
    if (A.rows != B.rows || A.cols != B.cols) throw std::invalid_argument("add: shape mismatch");
    Mat C = A;
    for (std::size_t e = 0; e < C.a.size(); ++e) C.a[e] += B.a[e];
    return C;
}

