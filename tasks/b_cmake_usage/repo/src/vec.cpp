#include "vec.hpp"

#include <cmath>

Vec2 add_scaled(Vec2 a, Vec2 b, double k) { return Vec2{a.x + b.x * k, a.y + b.y * k}; }

double length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }
