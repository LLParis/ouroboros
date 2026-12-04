#pragma once
#include <cstddef>
#include <vector>

// One contribution to a sparse matrix: `value` added at (row, col).
struct Triplet {
    std::size_t row = 0, col = 0;
    double value = 0.0;
};

// A rows x cols matrix in compressed sparse row form.
//
// Invariants of every matrix returned by csr_from_triplets:
//   - row_ptr has rows + 1 entries, row_ptr[0] == 0, row_ptr is
//     nondecreasing and row_ptr[rows] == nnz();
//   - the stored entries of row i are those at positions row_ptr[i] up to
//     (excluding) row_ptr[i + 1] of col_idx and values, and their column
//     indices are strictly increasing (so no position is stored twice);
//   - no stored value is 0.0.
struct CsrMatrix {
    std::size_t rows = 0, cols = 0;
    std::vector<std::size_t> row_ptr{0};
    std::vector<std::size_t> col_idx;
    std::vector<double> values;

    std::size_t nnz() const { return values.size(); }
};

// Builds the matrix whose entry (i, j) is the sum of the values of all
// triplets at (i, j), as in finite-element assembly. Triplets may come in any
// order and may repeat a position. A position whose contributions add up to
// exactly 0.0 is not stored. rows and cols may be 0, and rows may be empty.
// Throws std::out_of_range if a triplet has row >= rows or col >= cols, and
// std::invalid_argument if a value is not finite.
CsrMatrix csr_from_triplets(std::size_t rows, std::size_t cols, const std::vector<Triplet>& entries);

// Entry (i, j): the stored value, or 0.0 when nothing is stored there.
// Throws std::out_of_range if i >= rows or j >= cols.
double csr_at(const CsrMatrix& A, std::size_t i, std::size_t j);

// The product A x, a vector with A.rows entries. Throws
// std::invalid_argument unless x has exactly A.cols entries.
std::vector<double> csr_matvec(const CsrMatrix& A, const std::vector<double>& x);

// Entries (i, i) of a square matrix (0.0 where nothing is stored). Throws
// std::invalid_argument if A is not square.
std::vector<double> csr_diagonal(const CsrMatrix& A);

