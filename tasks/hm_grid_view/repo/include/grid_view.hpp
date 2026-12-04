#pragma once
#include <cstddef>

#include "grid.hpp"

// A rectangle of cells inside a Grid. A view owns nothing. It stays usable
// while its grid is alive and has not been resized, assigned to or moved
// from.
//
// Contract.
//  W1 Cell (r, c) of a view whose top-left corner is (row0, col0) is cell
//     (row0 + r, col0 + c) of the grid, for views of any width and for
//     views made from other views.
//  W2 A view must lie inside its grid: row0 + rows <= grid rows and
//     col0 + cols <= grid columns, and the same against the parent view for
//     sub(). A request that does not throws std::out_of_range. The test is
//     right for every size_t value; nothing in it may wrap around. Views
//     with 0 rows or 0 columns are allowed wherever that test passes.
//  W3 overlaps() is true exactly when the two views have at least one cell
//     in common. Views of different grids, and empty views, never overlap
//     anything.
//  W4 at(r, c) throws std::out_of_range unless r < rows() and c < cols().
class GridView {
public:
    // The whole grid.
    explicit GridView(Grid& grid);
    GridView(Grid& grid, std::size_t row0, std::size_t col0, std::size_t rows, std::size_t cols);

    // A rectangle of this view; row0 and col0 are relative to this view.
    GridView sub(std::size_t row0, std::size_t col0, std::size_t rows, std::size_t cols) const;

    std::size_t rows() const noexcept { return rows_; }
    std::size_t cols() const noexcept { return cols_; }

    // The first cell of row r of the view; r must be less than rows(). The
    // cols() cells of the row follow it in memory.
    int* row(std::size_t r) const noexcept;
    int& at(std::size_t r, std::size_t c) const;

    bool overlaps(const GridView& other) const noexcept;

private:
    Grid* grid_;
    std::size_t row0_, col0_, rows_, cols_;
};

