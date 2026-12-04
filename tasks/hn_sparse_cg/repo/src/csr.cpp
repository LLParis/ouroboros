#include "csr.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

CsrMatrix csr_from_triplets(std::size_t rows, std::size_t cols, const std::vector<Triplet>& entries) {
    for (const Triplet& t : entries) {
        if (t.row >= rows || t.col >= cols) throw std::out_of_range("csr_from_triplets: index out of range");
        if (!std::isfinite(t.value)) throw std::invalid_argument("csr_from_triplets: value is not finite");
    }
    std::vector<Triplet> sorted = entries;
    std::sort(sorted.begin(), sorted.end(), [](const Triplet& a, const Triplet& b) { return a.row < b.row; });

    CsrMatrix A;
    A.rows = rows;
    A.cols = cols;
    A.row_ptr.assign(rows + 1, 0);
    for (std::size_t k = 0; k < sorted.size(); ++k) {
        const Triplet& t = sorted[k];
        if (k > 0 && sorted[k - 1].row == t.row && A.col_idx.back() == t.col) {
            A.values.back() += t.value;
            continue;
        }
        A.col_idx.push_back(t.col);
        A.values.push_back(t.value);
        A.row_ptr[t.row + 1] = A.values.size();
    }
    return A;
}

double csr_at(const CsrMatrix& A, std::size_t i, std::size_t j) {
    if (i >= A.rows || j >= A.cols) throw std::out_of_range("csr_at: index out of range");
    const auto first = A.col_idx.begin() + static_cast<std::ptrdiff_t>(A.row_ptr[i]);
    const auto last = A.col_idx.begin() + static_cast<std::ptrdiff_t>(A.row_ptr[i + 1]);
    const auto it = std::lower_bound(first, last, j);
    if (it == last || *it != j) return 0.0;
    return A.values[static_cast<std::size_t>(it - A.col_idx.begin())];
}

std::vector<double> csr_matvec(const CsrMatrix& A, const std::vector<double>& x) {
    if (x.size() != A.rows) throw std::invalid_argument("csr_matvec: x has the wrong size");
    std::vector<double> y(A.rows, 0.0);
    for (std::size_t i = 0; i < A.rows; ++i) {
        double s = 0.0;
        for (std::size_t k = A.row_ptr[i]; k < A.row_ptr[i + 1]; ++k) s += A.values[k] * x[A.col_idx[k]];
        y[i] = s;
    }
    return y;
}

std::vector<double> csr_diagonal(const CsrMatrix& A) {
    if (A.rows != A.cols) throw std::invalid_argument("csr_diagonal: matrix is not square");
    std::vector<double> d(A.rows, 0.0);
    for (std::size_t i = 0; i < A.rows; ++i) d[i] = csr_at(A, i, i);
    return d;
}

