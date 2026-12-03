#include <algorithm>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "textkit.hpp"
#include "shapes.hpp"
#include "mini_test.hpp"

static geo::Path make_path(const std::string& name, int points) {
    geo::Path path(name);
    for (int i = 0; i < points; ++i) path.add(geo::Point{i, -i});
    return path;
}

namespace client {
struct Badge {
    int n;
};
inline std::ostream& operator<<(std::ostream& os, const Badge& b) { return os << '#' << b.n; }
inline std::size_t hash_value(const Badge& b) { return static_cast<std::size_t>(b.n); }
inline void swap(Badge& a, Badge& b) {
    const int n = a.n;
    a.n = b.n;
    b.n = n;
}

std::string show(const geo::Point& p, const geo::Path& path) {
    std::ostringstream os;
    os << Badge{7} << ' ' << p << ' ' << path;
    return os.str();
}
std::size_t hash_of(const geo::Point& p) { return hash_value(p); }
void exchange(geo::Path& a, geo::Path& b) { swap(a, b); }
}  // namespace client

TEST(points_print_through_stream_iterators) {
    const std::vector<geo::Point> pts = {{1, 2}, {-3, 4}};
    std::ostringstream os;
    std::copy(pts.begin(), pts.end(), std::ostream_iterator<geo::Point>(os, ";"));
    CHECK(os.str() == "(1, 2);(-3, 4);");
}

TEST(paths_print_through_kit) {
    CHECK(kit::to_text(make_path("none", 0)) == "none[]");
    CHECK(kit::to_text(make_path("one", 1)) == "one[(0, 0)]");
    std::vector<geo::Path> paths;
    paths.push_back(make_path("a", 2));
    paths.push_back(make_path("b", 0));
    CHECK(kit::join(paths, ", ") == "a[(0, 0) (1, -1)], b[]");
}

TEST(put_in_order_does_not_copy) {
    geo::Path a = make_path("long", 6);
    geo::Path b = make_path("short", 1);
    const int before = geo::Path::copies();
    kit::put_in_order(a, b);
    CHECK_EQ(geo::Path::copies(), before);
    CHECK(a.name() == "short");
    CHECK_EQ(a.size(), std::size_t(1));
    CHECK(b.name() == "long");
    CHECK_EQ(b.size(), std::size_t(6));
}

TEST(ranges_swap_does_not_copy) {
    static_assert(std::swappable<geo::Path>);
    geo::Path a = make_path("a", 2);
    geo::Path b = make_path("b", 4);
    const int before = geo::Path::copies();
    std::ranges::swap(a, b);
    CHECK_EQ(geo::Path::copies(), before);
    CHECK(a.name() == "b");
    CHECK_EQ(a.size(), std::size_t(4));
    CHECK(b.name() == "a");
}

TEST(algorithms_that_swap_do_not_copy) {
    std::vector<geo::Path> paths;
    paths.reserve(3);
    paths.push_back(make_path("p0", 0));
    paths.push_back(make_path("p1", 1));
    paths.push_back(make_path("p2", 2));
    const int before = geo::Path::copies();
    std::iter_swap(paths.begin(), paths.begin() + 1);
    std::reverse(paths.begin(), paths.end());
    CHECK_EQ(geo::Path::copies(), before);
    CHECK(paths[0].name() == "p2");
    CHECK(paths[1].name() == "p0");
    CHECK(paths[2].name() == "p1");
    CHECK_EQ(paths[2].size(), std::size_t(1));
}

TEST(hash_through_kit) {
    const geo::Point p{5, 9};
    const geo::Point q{9, 5};
    CHECK(hash_value(p) == hash_value(geo::Point{5, 9}));
    CHECK(hash_value(p) != hash_value(q));
    const std::vector<geo::Point> both = {p, q};
    CHECK(kit::hash_all(both) == hash_value(p) * 31 + hash_value(q));
    CHECK(kit::hash_all(std::vector<geo::Point>{}) == std::size_t(0));
    CHECK(kit::hash_all(std::vector<int>{4}) == kit::hash_value(4));
}

TEST(reachable_from_a_client_namespace) {
    geo::Path a = make_path("a", 1);
    geo::Path b = make_path("b", 0);
    CHECK(client::show(geo::Point{1, 1}, b) == "#7 (1, 1) b[]");
    CHECK(client::hash_of(geo::Point{2, 3}) == hash_value(geo::Point{2, 3}));
    const int before = geo::Path::copies();
    client::exchange(a, b);
    CHECK_EQ(geo::Path::copies(), before);
    CHECK(a.name() == "b");
    CHECK_EQ(b.size(), std::size_t(1));
}

TEST(plain_calls_still_work) {
    geo::Path a = make_path("a", 1);
    geo::Path b = make_path("b", 2);
    const int before = geo::Path::copies();
    swap(a, b);
    CHECK_EQ(geo::Path::copies(), before);
    std::ostringstream os;
    os << kit::Indent{1} << a << ' ' << geo::Point{0, 8};
    CHECK(os.str() == " b[(0, 0) (1, -1)] (0, 8)");
}

TEST_MAIN
