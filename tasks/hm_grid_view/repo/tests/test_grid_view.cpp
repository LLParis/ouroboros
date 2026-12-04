#include <stdexcept>
#include <utility>
#include <vector>

#include "grid.hpp"
#include "grid_ops.hpp"
#include "grid_view.hpp"
#include "mini_test.hpp"

using Ints = std::vector<int>;

// A grid whose cell (r, c) holds 10 * r + c.
static Grid numbered(std::size_t rows, std::size_t cols) {
    Grid g(rows, cols);
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) g(r, c) = static_cast<int>(10 * r + c);
    }
    return g;
}

static Ints cells(const Grid& g) { return Ints(g.data(), g.data() + g.rows() * g.cols()); }

TEST(a_grid_holds_its_cells) {
    Grid g(2, 3, 7);
    CHECK_EQ(g.rows(), std::size_t(2));
    CHECK_EQ(g.cols(), std::size_t(3));
    g.at(1, 2) = 9;
    CHECK(cells(g) == (Ints{7, 7, 7, 7, 7, 9}));
    bool thrown = false;
    try {
        g.at(2, 0);
    } catch (const std::out_of_range&) {
        thrown = true;
    }
    CHECK(thrown);
}

TEST(a_copy_is_deep) {
    Grid a = numbered(2, 2);
    Grid b(a);
    b(0, 0) = 99;
    CHECK(cells(a) == (Ints{0, 1, 10, 11}));
    Grid c;
    c = b;
    CHECK(c == b);
    CHECK(!(c == a));
}

TEST(resize_keeps_the_cells_that_remain) {
    Grid g = numbered(2, 3);
    g.resize(3, 4, -1);
    CHECK(cells(g) == (Ints{0, 1, 2, -1, 10, 11, 12, -1, -1, -1, -1, -1}));
    g.resize(1, 4);
    CHECK(cells(g) == (Ints{0, 1, 2, -1}));
}

TEST(whole_grid_views_and_sums) {
    Grid g = numbered(3, 4);
    GridView all(g);
    CHECK_EQ(all.rows(), std::size_t(3));
    CHECK_EQ(sum(all), 138LL);
    CHECK_EQ(all.at(2, 3), 23);
    flip_rows(all);
    CHECK_EQ(g(0, 0), 20);
    CHECK_EQ(g(2, 3), 3);
}

TEST(whole_row_helpers) {
    Grid g = numbered(4, 3);
    GridView all(g);
    CHECK_EQ(max_of(all), 32);
    CHECK_EQ(count(all, 11), std::size_t(1));
    swap_views(all.sub(0, 0, 1, 3), all.sub(3, 0, 1, 3));
    Ints flat;
    flatten(all, flat);
    CHECK(flat == (Ints{30, 31, 32, 10, 11, 12, 20, 21, 22, 0, 1, 2}));
    flip_cols(all.sub(1, 0, 2, 3));
    CHECK_EQ(g(1, 0), 12);
    CHECK_EQ(g(2, 2), 20);
    Grid h(g);
    CHECK(equal(all, GridView(h)));
    h(3, 2) = 5;
    CHECK(!equal(all, GridView(h)));
    bool thrown = false;
    try {
        swap_views(all, all);
    } catch (const std::invalid_argument&) {
        thrown = true;
    }
    CHECK(thrown);
}

TEST(copy_between_two_grids) {
    Grid a = numbered(3, 3), b(3, 3, 0);
    copy(GridView(b), GridView(a));
    CHECK(a == b);
    Grid t(3, 3);
    transpose_into(GridView(t), GridView(a));
    CHECK_EQ(t(0, 2), 20);
    CHECK_EQ(t(2, 0), 2);
}

TEST(a_narrow_view_reaches_the_right_cells) {
    Grid g(4, 5, 0);
    GridView window(g, 1, 1, 2, 3);
    fill(window, 7);
    CHECK(cells(g) == (Ints{0, 0, 0, 0, 0, 0, 7, 7, 7, 0, 0, 7, 7, 7, 0, 0, 0, 0, 0, 0}));
    window.sub(1, 2, 1, 1).at(0, 0) = 9;
    CHECK_EQ(g(2, 3), 9);
    CHECK_EQ(sum(window), 44LL);
}

TEST(copy_onto_an_overlapping_rectangle_to_the_right) {
    Grid g = numbered(2, 6);
    GridView all(g);
    copy(all.sub(0, 2, 2, 4), all.sub(0, 0, 2, 4));
    CHECK(cells(g) == (Ints{0, 1, 0, 1, 2, 3, 10, 11, 10, 11, 12, 13}));
    scroll(all, 0, -2, -1);
    CHECK(cells(g) == (Ints{0, 1, 2, 3, -1, -1, 10, 11, 12, 13, -1, -1}));
}

TEST(a_moved_grid_keeps_its_cells) {
    Grid a = numbered(2, 2);
    Grid b(std::move(a));
    CHECK(cells(b) == (Ints{0, 1, 10, 11}));
    Grid c;
    c = std::move(b);
    CHECK_EQ(c(1, 1), 11);
}

TEST_MAIN

