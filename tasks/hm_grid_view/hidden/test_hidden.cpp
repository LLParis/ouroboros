#include <climits>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "grid.hpp"
#include "grid_ops.hpp"
#include "grid_view.hpp"
#include "mini_test.hpp"

using Ints = std::vector<int>;
using Table = std::vector<Ints>;

static Grid numbered(std::size_t rows, std::size_t cols) {
    Grid g(rows, cols);
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) g(r, c) = static_cast<int>(100 * r + c);
    }
    return g;
}

static Table table(const Grid& g) {
    Table t(g.rows(), Ints(g.cols()));
    for (std::size_t r = 0; r < g.rows(); ++r) {
        for (std::size_t c = 0; c < g.cols(); ++c) t[r][c] = g(r, c);
    }
    return t;
}

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

TEST(views_of_any_width_reach_their_own_cells) {
    for (std::size_t row0 = 0; row0 < 4; ++row0) {
        for (std::size_t col0 = 0; col0 < 6; ++col0) {
            Grid g = numbered(5, 7);
            Table want = table(g);
            GridView v(g, row0, col0, 2, 1 + col0 % 2);
            for (std::size_t r = 0; r < v.rows(); ++r) {
                for (std::size_t c = 0; c < v.cols(); ++c) {
                    CHECK_EQ(v.at(r, c), want[row0 + r][col0 + c]);
                    v.at(r, c) = -5;
                    want[row0 + r][col0 + c] = -5;
                }
            }
            CHECK(table(g) == want);
        }
    }
    Grid g = numbered(6, 6);
    GridView inner = GridView(g).sub(1, 2, 4, 3).sub(1, 1, 2, 2);
    CHECK_EQ(inner.at(0, 0), 203);
    CHECK_EQ(inner.at(1, 1), 304);
    CHECK(inner.row(1) == g.data() + 3 * 6 + 3);
    CHECK(throws<std::out_of_range>([&] { inner.at(2, 0); }));
    CHECK(throws<std::out_of_range>([&] { inner.at(0, 2); }));
}

TEST(overlapping_copies_in_every_direction) {
    for (int dr = -2; dr <= 2; ++dr) {
        for (int dc = -2; dc <= 2; ++dc) {
            Grid g = numbered(7, 7);
            Table want = table(g);
            const Table before = want;
            for (std::size_t r = 0; r < 3; ++r) {
                for (std::size_t c = 0; c < 3; ++c) want[2 + dr + r][2 + dc + c] = before[2 + r][2 + c];
            }
            GridView all(g);
            copy(all.sub(static_cast<std::size_t>(2 + dr), static_cast<std::size_t>(2 + dc), 3, 3), all.sub(2, 2, 3, 3));
            CHECK(table(g) == want);
        }
    }
    Grid g = numbered(3, 3), h(2, 2);
    CHECK(throws<std::invalid_argument>([&] { copy(GridView(h), GridView(g)); }));
    CHECK(throws<std::invalid_argument>([&] { copy(GridView(g).sub(0, 0, 2, 3), GridView(g).sub(0, 0, 3, 2)); }));
    CHECK(table(g) == table(numbered(3, 3)));
}

TEST(a_moved_from_grid_is_empty) {
    Grid a = numbered(3, 2);
    const int* block = a.data();
    Grid b(std::move(a));
    CHECK(b.data() == block);
    CHECK_EQ(a.rows() + a.cols(), std::size_t(0));
    CHECK(a.data() == nullptr);
    a.resize(1, 2, 4);
    CHECK_EQ(a(0, 1), 4);
    Grid& same = b;
    b = std::move(same);
    CHECK_EQ(b.rows(), std::size_t(3));
    CHECK_EQ(b(2, 1), 201);
    a = std::move(b);
    CHECK_EQ(b.rows() + b.cols(), std::size_t(0));
    CHECK(a.data() == block);
}

TEST(sizes_are_limited_without_wrapping) {
    CHECK(throws<std::length_error>([] { Grid g(SIZE_MAX, SIZE_MAX); }));
    CHECK(throws<std::length_error>([] { Grid g(SIZE_MAX / 2 + 1, 2); }));
    CHECK(throws<std::length_error>([] { Grid g((std::size_t(1) << 62) + 1, 4); }));
    CHECK(throws<std::length_error>([] { Grid g(Grid::kMaxCells + 1, 1); }));
    CHECK(throws<std::length_error>([] { Grid g(4097, 4096); }));
    Grid g = numbered(2, 2);
    CHECK(throws<std::length_error>([&] { g.resize(std::size_t(1) << 63, 2); }));
    CHECK(throws<std::length_error>([&] { g.resize(3, Grid::kMaxCells); }));
    CHECK(table(g) == table(numbered(2, 2)));
    Grid wide(0, SIZE_MAX), tall(SIZE_MAX, 0), full(4096, 4096);
    CHECK_EQ(wide.cols(), SIZE_MAX);
    CHECK_EQ(tall.rows(), SIZE_MAX);
    CHECK(wide.data() == nullptr && tall.data() == nullptr);
    CHECK_EQ(full(4095, 4095), 0);
}

TEST(resize_to_every_shape_keeps_what_remains) {
    for (std::size_t rows : {0, 1, 3, 6}) {
        for (std::size_t cols : {0, 1, 2, 5, 9}) {
            Grid g = numbered(3, 5);
            g.resize(rows, cols, -7);
            CHECK_EQ(g.rows(), rows);
            CHECK_EQ(g.cols(), cols);
            for (std::size_t r = 0; r < rows; ++r) {
                for (std::size_t c = 0; c < cols; ++c) {
                    CHECK_EQ(g.at(r, c), r < 3 && c < 5 ? static_cast<int>(100 * r + c) : -7);
                }
            }
            g.resize(2, 2, 1);
            g.resize(4, 4, 2);
            CHECK_EQ(g(3, 3), 2);
            CHECK_EQ(g(1, 1), rows > 1 && cols > 1 ? 101 : 1);
        }
    }
}

TEST(assignment_handles_itself_and_copies_deeply) {
    Grid g = numbered(3, 4);
    Grid& same = g;
    g = same;
    CHECK(table(g) == table(numbered(3, 4)));
    Grid other(1, 1, 5);
    other = g;
    g(0, 0) = -1;
    CHECK_EQ(other(0, 0), 0);
    CHECK_EQ(other.rows(), std::size_t(3));
    other = Grid();
    CHECK(other.data() == nullptr);
    CHECK(other == Grid());
    CHECK(!(other == g));
    CHECK(Grid(0, 3) == Grid(0, 3));
    CHECK(!(Grid(0, 3) == Grid(3, 0)));
}

TEST(views_must_lie_inside_their_grid) {
    Grid g = numbered(4, 6);
    CHECK(throws<std::out_of_range>([&] { GridView v(g, 3, 0, 2, 1); }));
    CHECK(throws<std::out_of_range>([&] { GridView v(g, 0, 5, 1, 2); }));
    CHECK(throws<std::out_of_range>([&] { GridView v(g, SIZE_MAX, 0, 2, 1); }));
    CHECK(throws<std::out_of_range>([&] { GridView v(g, 1, SIZE_MAX - 1, 1, 3); }));
    CHECK(throws<std::out_of_range>([&] { GridView v(g, 2, 0, SIZE_MAX, 1); }));
    CHECK(throws<std::out_of_range>([&] { GridView v(g, 5, 0, 0, 0); }));
    GridView edge(g, 4, 6, 0, 0);
    CHECK_EQ(edge.rows() + edge.cols(), std::size_t(0));
    GridView part(g, 1, 1, 2, 3);
    CHECK(throws<std::out_of_range>([&] { part.sub(1, 0, 2, 1); }));
    CHECK(throws<std::out_of_range>([&] { part.sub(0, SIZE_MAX, 1, 2); }));
    CHECK(throws<std::out_of_range>([&] { part.sub(SIZE_MAX - 1, 0, 3, 1); }));
    CHECK_EQ(part.sub(2, 3, 0, 0).rows(), std::size_t(0));
    CHECK_EQ(part.sub(1, 2, 1, 1).at(0, 0), 203);
}

TEST(copying_a_rectangle_downwards_onto_itself) {
    Grid g = numbered(6, 3);
    GridView all(g);
    copy(all.sub(1, 0, 5, 3), all.sub(0, 0, 5, 3));
    for (std::size_t r = 1; r < 6; ++r) CHECK_EQ(g(r, 1), static_cast<int>(100 * (r - 1) + 1));
    CHECK_EQ(g(0, 0), 0);
    Grid h = numbered(6, 3);
    GridView whole(h);
    copy(whole.sub(0, 0, 5, 3), whole.sub(1, 0, 5, 3));
    for (std::size_t r = 0; r < 5; ++r) CHECK_EQ(h(r, 2), static_cast<int>(100 * (r + 1) + 2));
    Grid k = numbered(5, 5);
    scroll(GridView(k), 2, 1, 0);
    CHECK_EQ(k(2, 1), 0);
    CHECK_EQ(k(4, 4), 203);
    CHECK_EQ(k(1, 3), 0);
    CHECK_EQ(k(3, 0), 0);
}

TEST(scroll_accepts_any_distance) {
    for (long dr : {0L, 1L, -1L, 3L, -3L, 4L, -4L, 1000L, LONG_MAX, LONG_MIN}) {
        for (long dc : {0L, 2L, -2L, 5L, -5L, 6L, LONG_MAX, LONG_MIN}) {
            Grid g = numbered(6, 7);
            const Table before = table(g);
            Table want(6, Ints(7, -3));
            for (long r = 0; r < 4; ++r) {
                for (long c = 0; c < 5; ++c) {
                    const bool row_ok = dr > -4 && dr < 4 && r + dr >= 0 && r + dr < 4;
                    const bool col_ok = dc > -5 && dc < 5 && c + dc >= 0 && c + dc < 5;
                    want[1 + r][1 + c] = -3;
                    if (row_ok && col_ok) want[1 + r + dr][1 + c + dc] = before[1 + r][1 + c];
                }
            }
            for (std::size_t r = 0; r < 6; ++r) {
                for (std::size_t c = 0; c < 7; ++c) {
                    if (r < 1 || r > 4 || c < 1 || c > 5) want[r][c] = before[r][c];
                }
            }
            Table fixed(6, Ints(7));
            for (std::size_t r = 0; r < 6; ++r) {
                for (std::size_t c = 0; c < 7; ++c) fixed[r][c] = want[r][c];
            }
            for (long r = 0; r < 4; ++r) {
                for (long c = 0; c < 5; ++c) {
                    const bool row_ok = dr > -4 && dr < 4 && r - dr >= 0 && r - dr < 4;
                    const bool col_ok = dc > -5 && dc < 5 && c - dc >= 0 && c - dc < 5;
                    fixed[1 + r][1 + c] = row_ok && col_ok ? before[1 + r - dr][1 + c - dc] : -3;
                }
            }
            scroll(GridView(g, 1, 1, 4, 5), dr, dc, -3);
            CHECK(table(g) == fixed);
        }
    }
}

TEST(transpose_checks_shape_and_overlap) {
    Grid g = numbered(4, 6), t(3, 2, -1);
    GridView all(g);
    transpose_into(GridView(t), all.sub(1, 2, 2, 3));
    CHECK(table(t) == (Table{{102, 202}, {103, 203}, {104, 204}}));
    CHECK(throws<std::invalid_argument>([&] { transpose_into(GridView(t), all.sub(0, 0, 3, 2)); }));
    CHECK(throws<std::invalid_argument>([&] { transpose_into(all.sub(0, 0, 3, 2), all.sub(2, 1, 2, 3)); }));
    CHECK(table(g) == table(numbered(4, 6)));
    transpose_into(all.sub(0, 0, 3, 2), all.sub(2, 2, 2, 3));
    CHECK_EQ(g(2, 1), 304);
    CHECK(all.sub(0, 0, 2, 2).overlaps(all.sub(1, 1, 2, 2)));
    CHECK(!all.sub(0, 0, 2, 2).overlaps(all.sub(2, 0, 2, 2)));
    CHECK(!all.sub(0, 0, 2, 2).overlaps(all.sub(0, 2, 2, 2)));
    CHECK(!all.sub(0, 0, 2, 2).overlaps(all.sub(1, 1, 0, 2)));
    CHECK(!all.overlaps(GridView(t)));
    CHECK(throws<std::invalid_argument>([&] { swap_views(all.sub(0, 0, 2, 2), all.sub(1, 1, 2, 2)); }));
    CHECK(throws<std::invalid_argument>([&] { swap_views(all.sub(0, 0, 2, 2), all.sub(2, 2, 2, 3)); }));
    CHECK(throws<std::invalid_argument>([&] { max_of(all.sub(1, 1, 0, 3)); }));
    const Table before = table(g);
    swap_views(all.sub(0, 4, 4, 1), all.sub(0, 5, 4, 1));
    flip_cols(all.sub(0, 4, 4, 2));
    CHECK(table(g) == before);
    Ints flat{1, 2, 3};
    flatten(all.sub(3, 4, 1, 2), flat);
    CHECK(flat == (Ints{304, 305}));
    CHECK(equal(all.sub(1, 0, 2, 2), all.sub(1, 0, 2, 2)));
    CHECK(!equal(all.sub(1, 0, 2, 2), all.sub(1, 0, 2, 3)));
    CHECK_EQ(count(all, 305), std::size_t(1));
    CHECK_EQ(max_of(all.sub(0, 3, 4, 3)), 305);
}

TEST(empty_grids_and_views_are_harmless) {
    Grid none, flat(0, 5), thin(3, 0);
    CHECK_EQ(flat.cols(), std::size_t(5));
    CHECK_EQ(thin.rows(), std::size_t(3));
    for (Grid* g : {&none, &flat, &thin}) {
        CHECK(g->data() == nullptr);
        GridView v(*g);
        fill(v, 3);
        flip_rows(v);
        scroll(v, 1, 1, 0);
        copy(v, v);
        CHECK_EQ(sum(v), 0LL);
        Grid copy_of(*g);
        CHECK(copy_of == *g);
    }
    flat.resize(2, 5, 8);
    CHECK_EQ(sum(GridView(flat)), 80LL);
    Grid big(1024, 1024, INT_MAX);
    CHECK_EQ(sum(GridView(big)), 1024LL * 1024LL * INT_MAX);
    Grid one = numbered(1, 1);
    flip_rows(GridView(one));
    copy(GridView(one), GridView(one));
    CHECK_EQ(one(0, 0), 0);
}

TEST(random_view_operations_match_a_model) {
    std::mt19937 gen(8086);
    for (int round = 0; round < 40; ++round) {
        const std::size_t rows = 1 + gen() % 7, cols = 1 + gen() % 7;
        Grid g(rows, cols);
        Table model(rows, Ints(cols, 0));
        for (int step = 0; step < 120; ++step) {
            const std::size_t r0 = gen() % rows, c0 = gen() % cols;
            const std::size_t h = 1 + gen() % (rows - r0), w = 1 + gen() % (cols - c0);
            GridView v(g, r0, c0, h, w);
            unsigned op = gen() % 4;
            if (op == 0) {
                const int value = static_cast<int>(gen() % 1000);
                fill(v, value);
                for (std::size_t r = 0; r < h; ++r) {
                    for (std::size_t c = 0; c < w; ++c) model[r0 + r][c0 + c] = value + 0;
                }
                v.at(h - 1, w - 1) = step;
                model[r0 + h - 1][c0 + w - 1] = step;
            } else if (op == 1) {
                const std::size_t r1 = gen() % (rows - h + 1), c1 = gen() % (cols - w + 1);
                const Table before = model;
                copy(GridView(g, r1, c1, h, w), v);
                for (std::size_t r = 0; r < h; ++r) {
                    for (std::size_t c = 0; c < w; ++c) model[r1 + r][c1 + c] = before[r0 + r][c0 + c];
                }
            } else if (op == 2) {
                flip_rows(v);
                for (std::size_t r = 0; r < h / 2; ++r) {
                    for (std::size_t c = 0; c < w; ++c) std::swap(model[r0 + r][c0 + c], model[r0 + h - 1 - r][c0 + c]);
                }
            } else {
                long long want = 0;
                for (std::size_t r = 0; r < h; ++r) {
                    for (std::size_t c = 0; c < w; ++c) want += model[r0 + r][c0 + c];
                }
                CHECK_EQ(sum(v), want);
            }
            CHECK(table(g) == model);
        }
    }
}

TEST_MAIN

