#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "pack/format.hpp"

namespace nav {

struct Waypoint {
    std::int32_t lat_e6 = 0;
    std::int32_t lon_e6 = 0;
    std::optional<std::string> note;
    bool operator==(const Waypoint&) const = default;
};

struct Route {
    std::string name;
    std::vector<Waypoint> points;
    bool closed = false;
    std::uint32_t revision = 0;
    bool operator==(const Route&) const = default;
};

}  // namespace nav

namespace pack {

// A waypoint is its three members in the order they are declared.
template <>
struct Format<nav::Waypoint> {
    static void put(Writer& out, const nav::Waypoint& point);
    static nav::Waypoint get(Reader& in);
};

}  // namespace pack

namespace nav {

// The payload of a route: name, points and closed, and after them revision.
// The revision was added in format version 2. A version 1 payload ends after
// `closed`, and a route read from one has revision 0.
void write_route(pack::Writer& out, const Route& route);  // always the newest layout
Route read_route(pack::Reader& in, int version);

}  // namespace nav
