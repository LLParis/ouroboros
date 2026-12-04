#include "archive.hpp"

namespace nav {

namespace {

Route read_frame(pack::Reader& in) {
    const std::uint8_t first = in.get_byte();
    const std::uint8_t second = in.get_byte();
    if (first != 'R' || second != 'T') throw pack::Malformed("this is not a route frame");
    const int version = in.get_byte();
    if (version < 1 || version > kFormatVersion) throw pack::Malformed("unknown format version");
    const std::uint64_t size = in.get_varint();
    if (size > in.remaining()) throw pack::Truncated("the frame is cut short");
    const std::uint8_t* payload = in.get_bytes(static_cast<std::size_t>(size));
    const std::uint32_t stored = in.get_fixed32();
    if (stored != pack::checksum(payload, static_cast<std::size_t>(size))) {
        throw pack::Malformed("the checksum does not match the payload");
    }
    pack::Reader body(payload, static_cast<std::size_t>(size));
    Route route = read_route(body, version);
    if (body.remaining() != 0) throw pack::Malformed("bytes left over in the payload");
    return route;
}

}  // namespace

pack::Bytes pack(const Route& route) {
    pack::Writer payload;
    write_route(payload, route);
    pack::Writer frame;
    frame.put_byte('R');
    frame.put_byte('T');
    frame.put_byte(static_cast<std::uint8_t>(kFormatVersion));
    frame.put_varint(payload.bytes().size());
    frame.put_bytes(payload.bytes().data(), payload.bytes().size());
    frame.put_fixed32(pack::checksum(payload.bytes().data(), payload.bytes().size()));
    return frame.bytes();
}

Route unpack(const pack::Bytes& bytes) {
    pack::Reader in(bytes);
    Route route = read_frame(in);
    if (in.remaining() != 0) throw pack::Malformed("bytes after the frame");
    return route;
}

std::vector<Route> unpack_all(const pack::Bytes& bytes) {
    pack::Reader in(bytes);
    std::vector<Route> routes;
    while (in.remaining() != 0) routes.push_back(read_frame(in));
    return routes;
}

}  // namespace nav
