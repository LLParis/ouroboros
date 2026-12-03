#pragma once
#include <cstddef>
#include <vector>

struct Triplet {
    std::size_t row, col;
    double value;
};

// Compressed sparse row matrix. Every shape is allowed: square, tall, wide,
// matrices with empty rows, and matrices with no entries at all.
class Csr {
public:
    // Entries may come in any order. Entries that share a coordinate are summed
    // into one stored entry. Within each row the stored columns strictly increase.
    // Throws std::out_of_range if an entry lies outside the matrix.
    Csr(std::size_t rows, std::size_t cols, const std::vector<Triplet>& entries);

    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }
    std::size_t nnz() const { return val_.size(); }
    const std::vector<std::size_t>& row_ptr() const { return ptr_; }
    const std::vector<std::size_t>& col_idx() const { return col_; }

    // The stored value at (row, col), or 0.0 when nothing is stored there.
    double at(std::size_t row, std::size_t col) const;

    // Returns A x, computed with OpenMP. Throws std::invalid_argument unless x
    // has cols() entries.
    std::vector<double> multiply(const std::vector<double>& x) const;

    // Returns A^T x, computed with OpenMP, with cols() entries. Throws
    // std::invalid_argument unless x has rows() entries.
    std::vector<double> multiply_transpose(const std::vector<double>& x) const;

    // The transpose as a new matrix that follows the same storage rules.
    Csr transpose() const;

private:
    void sort_rows();
    void merge_duplicates();
    std::size_t rows_, cols_;
    std::vector<std::size_t> ptr_, col_;
    std::vector<double> val_;
};
