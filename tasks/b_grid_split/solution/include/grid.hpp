#pragma once
#include <cstddef>
#include <deque>
#include <stdexcept>
#include <utility>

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
    Grid(std::size_t rows, std::size_t cols) : rows_(rows), cols_(cols), cells_(rows * cols) {}

    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }

    // Throws std::out_of_range unless r < rows() and c < cols().
    T& at(std::size_t r, std::size_t c) { return cells_[offset(r, c)]; }
    const T& at(std::size_t r, std::size_t c) const { return cells_[offset(r, c)]; }

    void fill(const T& value) { cells_.assign(cells_.size(), value); }

    // The result has rows() == cols() of this grid, and result.at(c, r) == at(r, c).
    Grid transposed() const {
        Grid out(cols_, rows_);
        for (std::size_t r = 0; r < rows_; ++r) {
            for (std::size_t c = 0; c < cols_; ++c) {
                out.at(c, r) = at(r, c);
            }
        }
        return out;
    }

    // Returns a grid of the same shape holding fn(cell) for every cell. fn may return
    // a type different from T.
    template <typename Fn>
    auto mapped(Fn fn) const -> Grid<decltype(fn(std::declval<const T&>()))> {
        Grid<decltype(fn(std::declval<const T&>()))> out(rows_, cols_);
        for (std::size_t r = 0; r < rows_; ++r) {
            for (std::size_t c = 0; c < cols_; ++c) {
                out.at(r, c) = fn(at(r, c));
            }
        }
        return out;
    }

    T total() const {
        T sum{};
        for (const T& cell : cells_) {
            sum = sum + cell;
        }
        return sum;
    }

private:
    std::size_t offset(std::size_t r, std::size_t c) const {
        if (r >= rows_ || c >= cols_) {
            throw std::out_of_range("grid index past end");
        }
        return r * cols_ + c;
    }
    std::size_t rows_;
    std::size_t cols_;
    std::deque<T> cells_;
};

extern template class Grid<int>;
extern template class Grid<double>;
