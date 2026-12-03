#include <string>

#include "grid.hpp"
#include "mini_test.hpp"

TEST(int_cells) {
    Grid<int> g(2, 3);
    g.at(1, 2) = 7;
    CHECK_EQ(g.rows(), std::size_t(2));
    CHECK_EQ(g.cols(), std::size_t(3));
    CHECK_EQ(g.at(1, 2), 7);
    CHECK_EQ(g.total(), 7);
}

TEST(string_cells) {
    Grid<std::string> g(2, 2);
    g.fill("ab");
    g.at(0, 1) = "cd";
    CHECK(g.at(0, 1) == "cd");
    CHECK(g.total() == "abcdabab");
}

TEST(transpose_keeps_cells) {
    Grid<double> g(2, 3);
    g.at(0, 2) = 1.5;
    Grid<double> t = g.transposed();
    CHECK_EQ(t.rows(), std::size_t(3));
    CHECK_EQ(t.cols(), std::size_t(2));
    CHECK_EQ(t.at(2, 0), 1.5);
}

TEST(mapped_same_type) {
    Grid<int> g(1, 2);
    g.fill(4);
    Grid<int> twice = g.mapped([](int v) { return v * 2; });
    CHECK_EQ(twice.at(0, 1), 8);
}

TEST(row_past_end_throws) {
    Grid<int> g(2, 3);
    bool threw = false;
    try {
        g.at(2, 0);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
