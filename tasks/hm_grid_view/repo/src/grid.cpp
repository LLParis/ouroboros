#include "grid.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

// Number of cells of a rows x cols grid, checked against T1.
static std::size_t cell_count(std::size_t rows, std::size_t cols) {
    const std::size_t cells = rows * cols;
    if (cells > Grid::kMaxCells) throw std::length_error("Grid: too many cells");
    return cells;
}

static int* new_block(std::size_t cells, int fill) {
    if (cells == 0) return nullptr;
    int* block = new int[cells];
    std::fill(block, block + cells, fill);
    return block;
}

Grid::Grid(std::size_t rows, std::size_t cols, int fill)
    : data_(new_block(cell_count(rows, cols), fill)), rows_(rows), cols_(cols) {}

Grid::Grid(const Grid& other) : data_(new_block(other.rows_ * other.cols_, 0)), rows_(other.rows_), cols_(other.cols_) {
    std::copy(other.data_, other.data_ + rows_ * cols_, data_);
}

Grid::Grid(Grid&& other) noexcept : data_(other.data_), rows_(other.rows_), cols_(other.cols_) {}

Grid& Grid::operator=(const Grid& other) {
    delete[] data_;
    data_ = new_block(other.rows_ * other.cols_, 0);
    rows_ = other.rows_;
    cols_ = other.cols_;
    std::copy(other.data_, other.data_ + rows_ * cols_, data_);
    return *this;
}

Grid& Grid::operator=(Grid&& other) noexcept {
    if (this != &other) {
        Grid taken(std::move(other));
        swap(taken);
    }
    return *this;
}

Grid::~Grid() { delete[] data_; }

void Grid::swap(Grid& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(rows_, other.rows_);
    std::swap(cols_, other.cols_);
}

int& Grid::at(std::size_t r, std::size_t c) {
    if (r >= rows_ || c >= cols_) throw std::out_of_range("Grid::at");
    return data_[r * cols_ + c];
}

int Grid::at(std::size_t r, std::size_t c) const {
    if (r >= rows_ || c >= cols_) throw std::out_of_range("Grid::at");
    return data_[r * cols_ + c];
}

void Grid::resize(std::size_t rows, std::size_t cols, int fill) {
    int* fresh = new_block(cell_count(rows, cols), fill);
    const std::size_t keep_rows = std::min(rows, rows_);
    for (std::size_t r = 0; r < keep_rows; ++r) std::copy(data_ + r * cols_, data_ + r * cols_ + cols_, fresh + r * cols);
    delete[] data_;
    data_ = fresh;
    rows_ = rows;
    cols_ = cols;
}

bool operator==(const Grid& a, const Grid& b) noexcept {
    return a.rows_ == b.rows_ && a.cols_ == b.cols_ && std::equal(a.data_, a.data_ + a.rows_ * a.cols_, b.data_);
}

