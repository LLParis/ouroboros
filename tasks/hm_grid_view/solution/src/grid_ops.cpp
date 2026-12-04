#include "grid_ops.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

void fill(const GridView& view, int value) {
    for (std::size_t r = 0; r < view.rows(); ++r) std::fill(view.row(r), view.row(r) + view.cols(), value);
}

long long sum(const GridView& view) {
    long long total = 0;
    for (std::size_t r = 0; r < view.rows(); ++r) {
        const int* cells = view.row(r);
        for (std::size_t c = 0; c < view.cols(); ++c) total += cells[c];
    }
    return total;
}

void copy(const GridView& dst, const GridView& src) {
    if (dst.rows() != src.rows() || dst.cols() != src.cols()) throw std::invalid_argument("copy: shapes differ");
    if (dst.rows() == 0 || dst.cols() == 0) return;
    const std::size_t bytes = dst.cols() * sizeof(int);
    // Rows are taken in the order that never reads a row after writing it.
    const bool last_row_first = dst.row(0) > src.row(0);
    for (std::size_t i = 0; i < dst.rows(); ++i) {
        const std::size_t r = last_row_first ? dst.rows() - 1 - i : i;
        std::memmove(dst.row(r), src.row(r), bytes);
    }
}

void scroll(const GridView& view, long dr, long dc, int fill_value) {
    const std::size_t rows = view.rows(), cols = view.cols();
    const std::size_t down = dr > 0 ? static_cast<std::size_t>(dr) : 0;
    const std::size_t up = dr < 0 ? std::size_t(0) - static_cast<std::size_t>(dr) : 0;
    const std::size_t right = dc > 0 ? static_cast<std::size_t>(dc) : 0;
    const std::size_t left = dc < 0 ? std::size_t(0) - static_cast<std::size_t>(dc) : 0;
    if (down + up >= rows || right + left >= cols) {
        fill(view, fill_value);
        return;
    }
    const std::size_t keep_rows = rows - down - up, keep_cols = cols - right - left;
    copy(view.sub(down, right, keep_rows, keep_cols), view.sub(up, left, keep_rows, keep_cols));
    fill(view.sub(0, 0, down, cols), fill_value);
    fill(view.sub(rows - up, 0, up, cols), fill_value);
    fill(view.sub(0, 0, rows, right), fill_value);
    fill(view.sub(0, cols - left, rows, left), fill_value);
}

void flip_rows(const GridView& view) {
    for (std::size_t top = 0, bottom = view.rows(); top + 1 < bottom; ++top) {
        --bottom;
        std::swap_ranges(view.row(top), view.row(top) + view.cols(), view.row(bottom));
    }
}

void flip_cols(const GridView& view) {
    for (std::size_t r = 0; r < view.rows(); ++r) std::reverse(view.row(r), view.row(r) + view.cols());
}

bool equal(const GridView& a, const GridView& b) {
    if (a.rows() != b.rows() || a.cols() != b.cols()) return false;
    for (std::size_t r = 0; r < a.rows(); ++r) {
        if (!std::equal(a.row(r), a.row(r) + a.cols(), b.row(r))) return false;
    }
    return true;
}

std::size_t count(const GridView& view, int value) {
    std::size_t found = 0;
    for (std::size_t r = 0; r < view.rows(); ++r) {
        found += static_cast<std::size_t>(std::count(view.row(r), view.row(r) + view.cols(), value));
    }
    return found;
}

int max_of(const GridView& view) {
    if (view.rows() == 0 || view.cols() == 0) throw std::invalid_argument("max_of: empty view");
    int best = view.row(0)[0];
    for (std::size_t r = 0; r < view.rows(); ++r) best = std::max(best, *std::max_element(view.row(r), view.row(r) + view.cols()));
    return best;
}

void swap_views(const GridView& a, const GridView& b) {
    if (a.rows() != b.rows() || a.cols() != b.cols()) throw std::invalid_argument("swap_views: shapes differ");
    if (a.overlaps(b)) throw std::invalid_argument("swap_views: the views overlap");
    for (std::size_t r = 0; r < a.rows(); ++r) std::swap_ranges(a.row(r), a.row(r) + a.cols(), b.row(r));
}

void flatten(const GridView& view, std::vector<int>& out) {
    std::vector<int> cells;
    cells.reserve(view.rows() * view.cols());
    for (std::size_t r = 0; r < view.rows(); ++r) cells.insert(cells.end(), view.row(r), view.row(r) + view.cols());
    out.swap(cells);
}

void transpose_into(const GridView& dst, const GridView& src) {
    if (dst.rows() != src.cols() || dst.cols() != src.rows()) throw std::invalid_argument("transpose_into: shape");
    if (dst.overlaps(src)) throw std::invalid_argument("transpose_into: the views overlap");
    for (std::size_t r = 0; r < src.rows(); ++r) {
        for (std::size_t c = 0; c < src.cols(); ++c) dst.row(c)[r] = src.row(r)[c];
    }
}

