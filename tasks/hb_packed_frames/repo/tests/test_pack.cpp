#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "archive.hpp"
#include "mini_test.hpp"
#include "model.hpp"
#include "pack/buffer.hpp"
#include "pack/format.hpp"

using pack::Bytes;

template <typename T>
static bool survives(const T& value) {
    return pack::from_bytes<T>(pack::to_bytes(value)) == value;
}

template <typename Error, typename Fn>
static bool throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

static nav::Route sample_route() {
    nav::Route route;
    route.name = "harbour loop";
    route.points.push_back(nav::Waypoint{47606200, -122332100, std::string("start")});
    route.points.push_back(nav::Waypoint{47620500, -122349300, std::nullopt});
    route.closed = true;
    route.revision = 7;
    return route;
}

TEST(varint_bytes) {
    pack::Writer out;
    out.put_varint(0);
    out.put_varint(127);
    out.put_varint(300);
    CHECK(out.bytes() == (Bytes{0x00, 0x7f, 0xac, 0x02}));
    pack::Reader in(out.bytes());
    CHECK(in.get_varint() == 0u);
    CHECK(in.get_varint() == 127u);
    CHECK(in.get_varint() == 300u);
    CHECK(in.remaining() == 0u);
}

TEST(fixed32_is_least_significant_byte_first) {
    pack::Writer out;
    out.put_fixed32(0x01020304u);
    CHECK(out.bytes() == (Bytes{4, 3, 2, 1}));
    pack::Reader in(out.bytes());
    CHECK(in.get_fixed32() == 0x01020304u);
}

TEST(integers_round_trip) {
    CHECK(survives<std::uint8_t>(200));
    CHECK(survives<std::uint32_t>(4000000000u));
    CHECK(survives<std::int32_t>(-5));
    CHECK(survives<std::int64_t>(1234567));
    CHECK(pack::to_bytes<std::uint16_t>(5) == Bytes{5});
}

TEST(strings_and_bools) {
    CHECK(survives(std::string("plain text")));
    CHECK(survives(std::string()));
    CHECK(pack::to_bytes(std::string("ab")) == (Bytes{2, 'a', 'b'}));
    CHECK(pack::to_bytes(true) == Bytes{1});
    CHECK(survives(false));
}

TEST(vectors_and_optionals) {
    CHECK(survives(std::vector<std::uint32_t>{1, 2, 300}));
    CHECK(survives(std::vector<std::string>{"a", "", "ccc"}));
    CHECK(survives(std::optional<std::string>("note")));
    CHECK(survives(std::optional<std::int32_t>()));
    CHECK(pack::to_bytes(std::vector<std::uint8_t>{9, 8}) == (Bytes{2, 9, 8}));
}

TEST(waypoints_round_trip) {
    CHECK(survives(nav::Waypoint{47606200, -122332100, std::string("pier")}));
    CHECK(survives(nav::Waypoint{-33868800, 151209300, std::nullopt}));
}

TEST(routes_pack_and_unpack) {
    const nav::Route route = sample_route();
    const Bytes frame = nav::pack(route);
    CHECK(frame[0] == 'R');
    CHECK(frame[1] == 'T');
    CHECK(frame[2] == 2);
    CHECK(nav::unpack(frame) == route);
    CHECK(nav::unpack(nav::pack(nav::Route{})) == nav::Route{});
}

TEST(damaged_frames_are_malformed) {
    Bytes frame = nav::pack(sample_route());
    frame[6] ^= 0x20;
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame); }));
    Bytes other = nav::pack(sample_route());
    other[0] = 'X';
    CHECK(throws<pack::Malformed>([&] { nav::unpack(other); }));
}

TEST(a_frame_without_its_last_byte_is_truncated) {
    Bytes frame = nav::pack(sample_route());
    frame.pop_back();
    CHECK(throws<pack::Truncated>([&] { nav::unpack(frame); }));
    CHECK(throws<pack::Truncated>([] { pack::from_bytes<std::string>(Bytes{5, 'a', 'b'}); }));
}

TEST_MAIN
