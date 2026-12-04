#include "grid_view.hpp"

#include <stdexcept>

// True when the span start .. start + length fits in 0 .. limit.
static bool fits(std::size_t start, std::size_t length, std::size_t limit) {
    return start <= limit && length <= limit - start;
}

GridView::GridView(Grid& grid) : grid_(&grid), row0_(0), col0_(0), rows_(grid.rows()), cols_(grid.cols()) {}

GridView::GridView(Grid& grid, std::size_t row0, std::size_t col0, std::size_t rows, std::size_t cols)
    : grid_(&grid), row0_(row0), col0_(col0), rows_(rows), cols_(cols) {
    if (!fits(row0, rows, grid.rows()) || !fits(col0, cols, grid.cols())) throw std::out_of_range("GridView");
}

GridView GridView::sub(std::size_t row0, std::size_t col0, std::size_t rows, std::size_t cols) const {
    if (!fits(row0, rows, rows_) || !fits(col0, cols, cols_)) throw std::out_of_range("GridView::sub");
    return GridView(*grid_, row0_ + row0, col0_ + col0, rows, cols);
}

int* GridView::row(std::size_t r) const noexcept {
    return grid_->data() + (row0_ + r) * grid_->cols() + col0_;
}

int& GridView::at(std::size_t r, std::size_t c) const {
    if (r >= rows_ || c >= cols_) throw std::out_of_range("GridView::at");
    return row(r)[c];
}

bool GridView::overlaps(const GridView& other) const noexcept {
    if (grid_ != other.grid_ || rows_ == 0 || cols_ == 0 || other.rows_ == 0 || other.cols_ == 0) return false;
    const bool rows_meet = row0_ < other.row0_ + other.rows_ && other.row0_ < row0_ + rows_;
    const bool cols_meet = col0_ < other.col0_ + other.cols_ && other.col0_ < col0_ + cols_;
    return rows_meet && cols_meet;
}

