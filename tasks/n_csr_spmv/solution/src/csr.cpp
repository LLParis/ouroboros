#include "csr.hpp"

#include <omp.h>

#include <stdexcept>

Csr::Csr(std::size_t rows, std::size_t cols, const std::vector<Triplet>& entries)
    : rows_(rows), cols_(cols), ptr_(rows + 1, 0) {
    for (const Triplet& e : entries) {
        if (e.row >= rows_ || e.col >= cols_) throw std::out_of_range("entry outside matrix");
        ++ptr_[e.row + 1];
    }
    for (std::size_t r = 0; r < rows_; ++r) ptr_[r + 1] += ptr_[r];
    col_.resize(entries.size());
    val_.resize(entries.size());
    std::vector<std::size_t> next(ptr_);
    for (const Triplet& e : entries) {
        std::size_t p = next[e.row]++;
        col_[p] = e.col;
        val_[p] = e.value;
    }
    sort_rows();
    merge_duplicates();
}

void Csr::sort_rows() {
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t k = ptr_[r] + 1; k < ptr_[r + 1]; ++k) {
            std::size_t c = col_[k];
            double v = val_[k];
            std::size_t j = k;
            while (j > ptr_[r] && col_[j - 1] > c) {
                col_[j] = col_[j - 1];
                val_[j] = val_[j - 1];
                --j;
            }
            col_[j] = c;
            val_[j] = v;
        }
    }
}

void Csr::merge_duplicates() {
    std::size_t w = 0, start = 0;
    for (std::size_t r = 0; r < rows_; ++r) {
        std::size_t row_start = w, end = ptr_[r + 1];
        for (std::size_t k = start; k < end; ++k) {
            if (w > row_start && col_[w - 1] == col_[k]) {
                val_[w - 1] += val_[k];
            } else {
                col_[w] = col_[k];
                val_[w] = val_[k];
                ++w;
            }
        }
        ptr_[r + 1] = w;
        start = end;
    }
    col_.resize(w);
    val_.resize(w);
}

double Csr::at(std::size_t row, std::size_t col) const {
    for (std::size_t k = ptr_.at(row); k < ptr_.at(row + 1); ++k) {
        if (col_[k] == col) return val_[k];
    }
    return 0.0;
}

std::vector<double> Csr::multiply(const std::vector<double>& x) const {
    if (x.size() != cols_) throw std::invalid_argument("x has the wrong length");
    std::vector<double> y(rows_, 0.0);
#pragma omp parallel for schedule(static)
    for (long r = 0; r < static_cast<long>(rows_); ++r) {
        double sum = 0.0;
        for (std::size_t k = ptr_[r]; k < ptr_[r + 1]; ++k) sum += val_[k] * x[col_[k]];
        y[r] = sum;
    }
    return y;
}

std::vector<double> Csr::multiply_transpose(const std::vector<double>& x) const {
    if (x.size() != rows_) throw std::invalid_argument("x has the wrong length");
    std::vector<std::vector<double>> parts(omp_get_max_threads(), std::vector<double>(cols_, 0.0));
#pragma omp parallel for schedule(static)
    for (long r = 0; r < static_cast<long>(rows_); ++r) {
        std::vector<double>& mine = parts[omp_get_thread_num()];
        for (std::size_t k = ptr_[r]; k < ptr_[r + 1]; ++k) mine[col_[k]] += val_[k] * x[r];
    }
    std::vector<double> y(cols_, 0.0);
    for (const std::vector<double>& part : parts) {
        for (std::size_t c = 0; c < cols_; ++c) y[c] += part[c];
    }
    return y;
}

Csr Csr::transpose() const {
    Csr t(cols_, rows_, {});
    t.col_.resize(nnz());
    t.val_.resize(nnz());
    for (std::size_t c : col_) ++t.ptr_[c + 1];
    for (std::size_t c = 0; c < cols_; ++c) t.ptr_[c + 1] += t.ptr_[c];
    std::vector<std::size_t> next(t.ptr_);
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t k = ptr_[r]; k < ptr_[r + 1]; ++k) {
            std::size_t p = next[col_[k]]++;
            t.col_[p] = r;
            t.val_[p] = val_[k];
        }
    }
    return t;
}
