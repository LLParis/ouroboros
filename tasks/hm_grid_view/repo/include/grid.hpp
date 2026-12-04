#pragma once
#include <cstddef>

// A rows() x cols() table of ints stored row after row in one block.
//
// Contract.
//  T1 Sizes. A grid never has more than kMaxCells cells. Asking for more, in
//     the constructor or in resize(), throws std::length_error, and that is
//     so for every pair of size_t values: the cell count is never computed
//     in a way that can wrap around. A grid with 0 rows or 0 columns is
//     valid; it keeps both dimensions as given, owns no memory, and data()
//     is nullptr.
//  T2 Strong guarantee. A constructor, assignment or resize() that throws
//     leaves every existing grid exactly as it was.
//  T3 Copies. A copy is deep. g = g leaves g unchanged.
//  T4 Moves. A moved-from grid has 0 rows and 0 columns and owns no memory.
//     Moving a grid into itself leaves it unchanged. No block is freed twice.
//  T5 resize(rows, cols, fill) keeps the value of every cell (r, c) that
//     exists both before and after, and gives every other cell the value
//     fill.
//  T6 at(r, c) throws std::out_of_range unless r < rows() and c < cols().
class Grid {
public:
    static constexpr std::size_t kMaxCells = std::size_t(1) << 24;

    Grid() noexcept = default;
    Grid(std::size_t rows, std::size_t cols, int fill = 0);
    Grid(const Grid& other);
    Grid(Grid&& other) noexcept;
    Grid& operator=(const Grid& other);
    Grid& operator=(Grid&& other) noexcept;
    ~Grid();

    std::size_t rows() const noexcept { return rows_; }
    std::size_t cols() const noexcept { return cols_; }
    int* data() noexcept { return data_; }
    const int* data() const noexcept { return data_; }

    int& at(std::size_t r, std::size_t c);
    int at(std::size_t r, std::size_t c) const;
    // Unchecked access.
    int& operator()(std::size_t r, std::size_t c) noexcept { return data_[r * cols_ + c]; }
    int operator()(std::size_t r, std::size_t c) const noexcept { return data_[r * cols_ + c]; }

    void resize(std::size_t rows, std::size_t cols, int fill = 0);
    void swap(Grid& other) noexcept;

    friend bool operator==(const Grid& a, const Grid& b) noexcept;

private:
    int* data_ = nullptr;
    std::size_t rows_ = 0;
    std::size_t cols_ = 0;
};

