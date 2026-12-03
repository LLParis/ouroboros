#pragma once
#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

namespace geo {

struct Point {
    int x;
    int y;
    friend bool operator==(const Point& a, const Point& b) = default;
};

// A named run of points. Paths can be large, so the class counts every copy the program
// makes of one, and code that only reorders paths must not copy them.
class Path {
public:
    explicit Path(std::string name);
    Path(const Path& other);
    Path& operator=(const Path& other);

    const std::string& name() const { return name_; }
    void add(Point p) { points_.push_back(p); }
    std::size_t size() const { return points_.size(); }
    const Point& at(std::size_t i) const { return points_.at(i); }

    // Paths order by their number of points.
    friend bool operator<(const Path& a, const Path& b) { return a.size() < b.size(); }

    // How many times a Path has been copy-constructed or copy-assigned so far.
    static int copies();

    // Trades name and points with other. Copies nothing.
    void swap_with(Path& other) noexcept;

private:
    std::string name_;
    std::vector<Point> points_;
};

}  // namespace geo

// The four operations below are the ones Point and Path are printed, swapped and hashed
// with. Generic code calls them unqualified from inside its own namespace, as in
// `os << p`, `using std::swap; swap(a, b);` and `hash_value(p)`. That holds for
// include/textkit.hpp, for the standard library (stream iterators, std::ranges::swap,
// algorithms that swap elements) and for client code in any namespace, and every such
// call must end up in the function declared here.

// "(x, y)", as in "(3, -4)".
std::ostream& operator<<(std::ostream& os, const geo::Point& p);

// "<name>[<point> <point> ...]", as in "edge[(0, 0) (2, 5)]", and "<name>[]" when empty.
std::ostream& operator<<(std::ostream& os, const geo::Path& path);

// Exchanges two paths, names included, without copying either one.
void swap(geo::Path& a, geo::Path& b) noexcept;

// Equal points have equal hashes, and (x, y) and (y, x) have different ones unless x == y.
std::size_t hash_value(const geo::Point& p);
