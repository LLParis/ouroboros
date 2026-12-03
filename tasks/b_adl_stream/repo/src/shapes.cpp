#include "shapes.hpp"

#include <ostream>
#include <utility>

namespace geo {

static int copy_count = 0;

Path::Path(std::string name) : name_(std::move(name)) {}

Path::Path(const Path& other) : name_(other.name_), points_(other.points_) { ++copy_count; }

Path& Path::operator=(const Path& other) {
    name_ = other.name_;
    points_ = other.points_;
    ++copy_count;
    return *this;
}

int Path::copies() { return copy_count; }

void Path::swap_with(Path& other) noexcept {
    name_.swap(other.name_);
    points_.swap(other.points_);
}

}  // namespace geo

std::ostream& operator<<(std::ostream& os, const geo::Point& p) {
    return os << '(' << p.x << ", " << p.y << ')';
}

std::ostream& operator<<(std::ostream& os, const geo::Path& path) {
    os << path.name() << '[';
    for (std::size_t i = 0; i < path.size(); ++i) {
        if (i != 0) os << ' ';
        os << path.at(i);
    }
    return os << ']';
}

void swap(geo::Path& a, geo::Path& b) noexcept { a.swap_with(b); }

std::size_t hash_value(const geo::Point& p) {
    return static_cast<std::size_t>(p.x) * 1000003u + static_cast<std::size_t>(p.y);
}
