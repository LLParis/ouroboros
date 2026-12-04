#pragma once

namespace geo {

struct Point {
    int x = 0;
    int y = 0;
    friend bool operator==(const Point&, const Point&) = default;
};

// An axis-aligned box given by two corners.
struct Rect {
    Point low;
    Point high;
    friend bool operator==(const Rect&, const Rect&) = default;
};

inline int width(const Rect& rect) { return rect.high.x - rect.low.x; }
inline int height(const Rect& rect) { return rect.high.y - rect.low.y; }

}  // namespace geo
