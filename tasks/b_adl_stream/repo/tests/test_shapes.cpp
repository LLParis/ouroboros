#include <cstddef>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "shapes.hpp"
#include "textkit.hpp"

static geo::Path make_path(const std::string& name, int points) {
    geo::Path path(name);
    for (int i = 0; i < points; ++i) path.add(geo::Point{i, i * i});
    return path;
}

TEST(point_as_text) {
    CHECK(kit::to_text(geo::Point{3, -4}) == "(3, -4)");
    CHECK(kit::to_text(kit::Indent{2}) == "  ");
}

TEST(path_as_text) {
    geo::Path edge("edge");
    edge.add(geo::Point{0, 0});
    edge.add(geo::Point{2, 5});
    CHECK(kit::to_text(edge) == "edge[(0, 0) (2, 5)]");
}

TEST(join_points) {
    const std::vector<geo::Point> corners = {{0, 0}, {4, 0}, {4, 3}};
    CHECK(kit::join(corners, " | ") == "(0, 0) | (4, 0) | (4, 3)");
}

TEST(put_in_order_sorts_by_size) {
    geo::Path a = make_path("long", 5);
    geo::Path b = make_path("short", 2);
    kit::put_in_order(a, b);
    CHECK(a.name() == "short");
    CHECK(b.name() == "long");
    CHECK_EQ(b.size(), std::size_t(5));
    kit::put_in_order(a, b);
    CHECK(a.name() == "short");
}

TEST(hash_all_depends_on_order) {
    const std::vector<geo::Point> forward = {{1, 2}, {3, 4}};
    const std::vector<geo::Point> backward = {{3, 4}, {1, 2}};
    CHECK(kit::hash_all(forward) != kit::hash_all(backward));
    CHECK(kit::hash_all(forward) == kit::hash_all(std::vector<geo::Point>{{1, 2}, {3, 4}}));
}

TEST(path_copies_are_counted) {
    const geo::Path a = make_path("a", 3);
    const int before = geo::Path::copies();
    geo::Path b(a);
    CHECK_EQ(geo::Path::copies(), before + 1);
    b = a;
    CHECK_EQ(geo::Path::copies(), before + 2);
}

TEST_MAIN
