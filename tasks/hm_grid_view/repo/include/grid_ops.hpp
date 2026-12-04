#pragma once
#include <cstddef>
#include <vector>

#include "grid_view.hpp"

// Operations on rectangles of cells. None of them reads or writes a cell
// outside the views it is given. An operation that throws changes nothing.

void fill(const GridView& view, int value);

// The sum of the cells. It is exact for any view a Grid can hold.
long long sum(const GridView& view);

// Copies src to dst. The two must have the same number of rows and of
// columns; otherwise std::invalid_argument. They may be rectangles of the
// same grid that overlap in any way; the result is always what it would be
// if src had first been copied to separate memory.
void copy(const GridView& dst, const GridView& src);

// Moves the contents of the view by dr rows and dc columns (positive is down
// and right). Cells whose new place is outside the view are lost, and every
// cell that receives no content gets fill_value. Any values of dr and dc are
// accepted; a move by at least the view's height or width in either
// direction leaves the whole view filled with fill_value.
void scroll(const GridView& view, long dr, long dc, int fill_value);

// Reverses the order of the rows.
void flip_rows(const GridView& view);

// Reverses the order of the columns.
void flip_cols(const GridView& view);

// True when the two views have the same shape and equal cells. They may
// overlap.
bool equal(const GridView& a, const GridView& b);

// Number of cells that hold value.
std::size_t count(const GridView& view, int value);

// The largest cell. Throws std::invalid_argument for a view without cells.
int max_of(const GridView& view);

// Exchanges the cells of two views of the same shape. Throws
// std::invalid_argument when the shapes differ or the views have a cell in
// common.
void swap_views(const GridView& a, const GridView& b);

// Writes the cells of the view, row after row, into out, replacing what was
// there.
void flatten(const GridView& view, std::vector<int>& out);

// Sets dst(c, r) = src(r, c) for every cell of src. dst must have as many
// rows as src has columns and as many columns as src has rows, and the two
// views must not have a cell in common; otherwise std::invalid_argument.
void transpose_into(const GridView& dst, const GridView& src);

