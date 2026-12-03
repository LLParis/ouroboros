#include "grid.hpp"

#include <stdexcept>

template <typename T>
Grid<T>::Grid(std::size_t rows, std::size_t cols) : rows_(rows), cols_(cols), cells_(rows * cols) {}

template <typename T>
std::size_t Grid<T>::offset(std::size_t r, std::size_t c) const {
    const std::size_t pos = r * cols_ + c;
    if (pos >= cells_.size()) {
        throw std::out_of_range("grid index past end");
    }
    return pos;
}

template <typename T>
T& Grid<T>::at(std::size_t r, std::size_t c) {
    return cells_[offset(r, c)];
}

template <typename T>
const T& Grid<T>::at(std::size_t r, std::size_t c) const {
    return cells_[offset(r, c)];
}

template <typename T>
void Grid<T>::fill(const T& value) {
    cells_.assign(cells_.size(), value);
}

template <typename T>
Grid<T> Grid<T>::transposed() const {
    Grid out(cols_, rows_);
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t c = 0; c < cols_; ++c) {
            out.at(c, r) = at(r, c);
        }
    }
    return out;
}

template <typename T>
template <typename Fn>
auto Grid<T>::mapped(Fn fn) const -> Grid<decltype(fn(std::declval<const T&>()))> {
    Grid<decltype(fn(std::declval<const T&>()))> out(rows_, cols_);
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        out.cells_[i] = fn(cells_[i]);
    }
    return out;
}

template <typename T>
T Grid<T>::total() const {
    T sum{};
    for (const T& cell : cells_) {
        sum = sum + cell;
    }
    return sum;
}

template class Grid<int>;
template class Grid<double>;
