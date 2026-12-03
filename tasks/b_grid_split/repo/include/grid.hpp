#pragma once
#include <cstddef>
#include <utility>
#include <vector>

// A rows x cols table of cells, stored row by row.
//
// T may be any default-constructible, copyable type. bool, std::string and types
// defined in client code must all work. Only code that calls total() needs operator+.
//
// Grid<int> and Grid<double> are precompiled: libgrid.a carries every member of those
// two classes, and clients link to those copies through the declarations at the end
// of this file.
template <typename T>
class Grid {
public:
    Grid(std::size_t rows, std::size_t cols);

    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }

    // Throws std::out_of_range unless r < rows() and c < cols().
    T& at(std::size_t r, std::size_t c);
    const T& at(std::size_t r, std::size_t c) const;

    void fill(const T& value);

    // The result has rows() == cols() of this grid, and result.at(c, r) == at(r, c).
    Grid transposed() const;

    // Returns a grid of the same shape holding fn(cell) for every cell. fn may return
    // a type different from T.
    template <typename Fn>
    auto mapped(Fn fn) const -> Grid<decltype(fn(std::declval<const T&>()))>;

    T total() const;

private:
    std::size_t offset(std::size_t r, std::size_t c) const;
    std::size_t rows_;
    std::size_t cols_;
    std::vector<T> cells_;
};

extern template class Grid<int>;
extern template class Grid<double>;
