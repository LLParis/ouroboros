#include "geometry_codec.hpp"

std::string geometry_only_forms() {
    return wire::to_wire(geo::Rect{{1, 2}, {3, 4}}) + wire::to_wire(std::vector<geo::Point>{{5, 6}, {-7, 8}});
}

bool geometry_only_reads(const std::string& text, std::vector<geo::Rect>& out) { return wire::from_wire(text, out); }
