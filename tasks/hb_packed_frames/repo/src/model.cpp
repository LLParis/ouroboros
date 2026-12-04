#include "model.hpp"

namespace pack {

void Format<nav::Waypoint>::put(Writer& out, const nav::Waypoint& point) {
    encode(out, point.lat_e6);
    encode(out, point.lon_e6);
    encode(out, point.note);
}

nav::Waypoint Format<nav::Waypoint>::get(Reader& in) {
    nav::Waypoint point;
    point.lat_e6 = decode<std::int32_t>(in);
    point.lon_e6 = decode<std::int32_t>(in);
    point.note = decode<std::optional<std::string>>(in);
    return point;
}

}  // namespace pack

namespace nav {

void write_route(pack::Writer& out, const Route& route) {
    pack::encode(out, route.name);
    pack::encode(out, route.points);
    pack::encode(out, route.closed);
    pack::encode(out, route.revision);
}

Route read_route(pack::Reader& in, int version) {
    Route route;
    route.name = pack::decode<std::string>(in);
    route.points = pack::decode<std::vector<Waypoint>>(in);
    route.closed = pack::decode<bool>(in);
    if (version >= 2) route.revision = pack::decode<std::uint32_t>(in);
    return route;
}

}  // namespace nav
