#include <string>

#include "grid.hpp"
#include "mini_test.hpp"

// grid.hpp promises these copies in the library. This file is built without
// optimization, so it links only if the library really carries them.
extern template class Grid<int>;
extern template class Grid<double>;

namespace client {
struct Point {
    int x = 0;
    int y = 0;
};
}  // namespace client

TEST(bool_cells_read_and_write) {
    Grid<bool> g(2, 3);
    CHECK(!g.at(1, 2));
    g.at(1, 2) = true;
    CHECK(g.at(1, 2));
    bool& ref = g.at(0, 1);
    ref = true;
    CHECK(g.at(0, 1));
}

TEST(bool_fill_and_transpose) {
    Grid<bool> g(1, 2);
    g.fill(true);
    const Grid<bool> t = g.transposed();
    CHECK_EQ(t.rows(), std::size_t(2));
    const bool& cell = t.at(1, 0);
    CHECK(cell);
}

TEST(client_type_without_plus) {
    Grid<client::Point> g(2, 1);
    g.fill(client::Point{3, 4});
    g.at(1, 0).x = 9;
    Grid<client::Point> t = g.transposed();
    CHECK_EQ(t.at(0, 1).x, 9);
    CHECK_EQ(t.at(0, 0).y, 4);
}

TEST(mapped_changes_cell_type) {
    Grid<int> g(2, 2);
    g.at(1, 1) = 5;
    Grid<std::string> s = g.mapped([](int v) { return std::to_string(v); });
    CHECK(s.at(1, 1) == "5");
    CHECK(s.at(0, 0) == "0");
    Grid<int> lens = s.mapped([](const std::string& v) { return static_cast<int>(v.size()); });
    CHECK_EQ(lens.at(0, 1), 1);
}

TEST(mapped_to_bool_and_client_type) {
    Grid<int> g(1, 2);
    g.at(0, 1) = 3;
    Grid<bool> b = g.mapped([](int v) { return v > 0; });
    CHECK(b.at(0, 1));
    CHECK(!b.at(0, 0));
    Grid<client::Point> p = g.mapped([](int v) { return client::Point{v, v + 1}; });
    CHECK_EQ(p.at(0, 1).y, 4);
}

TEST(column_past_end_throws) {
    Grid<int> g(2, 3);
    bool threw = false;
    try {
        g.at(0, 3);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    const Grid<std::string> s(3, 1);
    threw = false;
    try {
        s.at(1, 1);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(precompiled_members_link) {
    Grid<int> a(2, 3);
    a.fill(2);
    a.at(1, 1) = 5;
    CHECK_EQ(a.total(), 15);
    CHECK_EQ(a.transposed().at(1, 1), 5);
    Grid<double> d(1, 2);
    d.fill(0.5);
    CHECK_EQ(d.total(), 1.0);
    CHECK_EQ(d.transposed().rows(), std::size_t(2));
}

TEST_MAIN
