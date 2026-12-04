#include <cstdint>
#include <limits>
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

static nav::Route sample_route(const std::string& name, std::uint32_t revision) {
    nav::Route route;
    route.name = name;
    route.points.push_back(nav::Waypoint{1000, -2000, std::string("a")});
    route.points.push_back(nav::Waypoint{-3000, 4000, std::nullopt});
    route.closed = true;
    route.revision = revision;
    return route;
}

// A frame built by hand from the layout in include/archive.hpp.
static Bytes frame_of(int version, const Bytes& payload) {
    pack::Writer frame;
    frame.put_byte('R');
    frame.put_byte('T');
    frame.put_byte(static_cast<std::uint8_t>(version));
    frame.put_varint(payload.size());
    frame.put_bytes(payload.data(), payload.size());
    const std::uint32_t digest = pack::checksum(payload.data(), payload.size());
    for (int shift = 0; shift <= 24; shift += 8) frame.put_byte(static_cast<std::uint8_t>(digest >> shift));
    return frame.bytes();
}

static Bytes payload_v1(const nav::Route& route) {
    pack::Writer out;
    pack::encode(out, route.name);
    pack::encode(out, route.points);
    pack::encode(out, route.closed);
    return out.bytes();
}

TEST(varints_cover_64_bits) {
    const std::uint64_t top = std::numeric_limits<std::uint64_t>::max();
    for (std::uint64_t value : {std::uint64_t(1) << 35, std::uint64_t(1) << 49, std::uint64_t(1) << 63, top}) {
        pack::Writer out;
        out.put_varint(value);
        pack::Reader in(out.bytes());
        CHECK(in.get_varint() == value);
        CHECK(in.remaining() == 0u);
    }
    CHECK(pack::to_bytes(top).size() == 10u);
    CHECK(survives<std::uint64_t>(top));
    const Bytes endless(11, 0x80);
    CHECK(throws<pack::Malformed>([&] {
        pack::Reader in(endless);
        in.get_varint();
    }));
}

TEST(small_signed_numbers_are_short) {
    CHECK(pack::to_bytes<std::int32_t>(0) == Bytes{0});
    CHECK(pack::to_bytes<std::int32_t>(-1) == Bytes{1});
    CHECK(pack::to_bytes<std::int64_t>(1) == Bytes{2});
    CHECK(pack::to_bytes<std::int64_t>(-2) == Bytes{3});
    CHECK(pack::to_bytes<std::int16_t>(-64) == Bytes{0x7f});
    CHECK(pack::to_bytes<std::int8_t>(64) == (Bytes{0x80, 0x01}));
}

TEST(signed_numbers_keep_their_whole_range) {
    CHECK(survives<std::int64_t>(-5000000000LL));
    CHECK(survives<std::int64_t>(5000000000LL));
    CHECK(survives(std::numeric_limits<std::int64_t>::min()));
    CHECK(survives(std::numeric_limits<std::int64_t>::max()));
    CHECK(survives(std::numeric_limits<std::int32_t>::min()));
    CHECK(pack::to_bytes<std::int64_t>(-5000000000LL).size() == 5u);
    CHECK(pack::to_bytes(std::numeric_limits<std::int64_t>::min()).size() == 10u);
}

TEST(numbers_that_do_not_fit_are_malformed) {
    CHECK(throws<pack::Malformed>([] { pack::from_bytes<std::uint8_t>(pack::to_bytes<std::uint32_t>(256)); }));
    CHECK(throws<pack::Malformed>([] { pack::from_bytes<std::int8_t>(pack::to_bytes<std::int32_t>(128)); }));
    CHECK(throws<pack::Malformed>([] { pack::from_bytes<std::int8_t>(pack::to_bytes<std::int32_t>(-129)); }));
    CHECK(pack::from_bytes<std::int8_t>(pack::to_bytes<std::int64_t>(-128)) == -128);
}

TEST(a_failed_read_leaves_the_reader_in_place) {
    const Bytes three = {0x81, 0x82, 0x83};
    pack::Reader in(three);
    CHECK(throws<pack::Truncated>([&] { in.get_fixed32(); }));
    CHECK(in.remaining() == 3u);
    CHECK(throws<pack::Truncated>([&] { in.get_bytes(4); }));
    CHECK(in.remaining() == 3u);
    CHECK(throws<pack::Truncated>([&] { in.get_varint(); }));
    CHECK(in.position() == 0u);
    CHECK(in.get_byte() == 0x81);
    CHECK(in.get_bytes(2)[1] == 0x83);
    CHECK(throws<pack::Truncated>([&] { in.get_byte(); }));
    CHECK(in.remaining() == 0u);
}

TEST(claimed_counts_are_checked_first) {
    pack::Writer huge;
    huge.put_varint(std::uint64_t(1) << 60);
    huge.put_byte(1);
    CHECK(throws<pack::Truncated>([&] { pack::from_bytes<std::vector<std::uint8_t>>(huge.bytes()); }));
    CHECK(throws<pack::Truncated>([&] { pack::from_bytes<std::vector<std::string>>(huge.bytes()); }));
    CHECK(throws<pack::Truncated>([&] { pack::from_bytes<std::string>(huge.bytes()); }));
    CHECK(throws<pack::Truncated>([] { pack::from_bytes<std::vector<std::uint32_t>>(Bytes{3, 1, 2}); }));
    CHECK(survives(std::vector<std::uint8_t>(300, 7)));
}

TEST(strings_hold_any_bytes) {
    const std::string odd("a\0b\xff\x80", 5);
    CHECK(survives(odd));
    CHECK(pack::to_bytes(odd).size() == 6u);
    CHECK(survives(std::string(1000, '\0')));
}

TEST(tags_are_zero_or_one) {
    CHECK(throws<pack::Malformed>([] { pack::from_bytes<bool>(Bytes{2}); }));
    CHECK(throws<pack::Malformed>([] { pack::from_bytes<std::optional<bool>>(Bytes{2, 1}); }));
    CHECK(throws<pack::Malformed>([] { pack::from_bytes<bool>(Bytes{1, 0}); }));
    CHECK(pack::from_bytes<std::optional<bool>>(Bytes{1, 0}) == std::optional<bool>(false));
}

TEST(nested_values_round_trip) {
    const std::vector<std::optional<std::vector<std::int64_t>>> nested = {
        std::nullopt, std::vector<std::int64_t>{}, std::vector<std::int64_t>{-1, 1, -70000}};
    CHECK(survives(nested));
    std::vector<nav::Waypoint> many;
    for (int i = 0; i < 200; ++i) many.push_back(nav::Waypoint{i * 1000, -i * 1000, std::to_string(i)});
    CHECK(survives(many));
}

TEST(version_1_frames_are_still_read) {
    const nav::Route route = sample_route("old", 0);
    CHECK(nav::unpack(frame_of(1, payload_v1(route))) == route);
    pack::Writer v2;
    nav::write_route(v2, sample_route("new", 12));
    CHECK(nav::unpack(frame_of(2, v2.bytes())).revision == 12u);
    CHECK(nav::unpack(frame_of(2, v2.bytes())) == nav::unpack(nav::pack(sample_route("new", 12))));
}

TEST(other_versions_are_malformed) {
    const Bytes payload = payload_v1(sample_route("x", 0));
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame_of(0, payload)); }));
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame_of(3, payload)); }));
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame_of(255, payload)); }));
}

TEST(one_frame_means_one_frame) {
    Bytes frame = nav::pack(sample_route("solo", 1));
    frame.push_back(0);
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame); }));
    Bytes two = nav::pack(sample_route("first", 1));
    const Bytes second = nav::pack(sample_route("second", 2));
    two.insert(two.end(), second.begin(), second.end());
    CHECK(throws<pack::Malformed>([&] { nav::unpack(two); }));
    const std::vector<nav::Route> routes = nav::unpack_all(two);
    CHECK(routes.size() == 2u);
    CHECK(routes[0].name == "first");
    CHECK(routes[1] == sample_route("second", 2));
    CHECK(nav::unpack_all(Bytes{}).empty());
}

TEST(every_cut_frame_is_truncated) {
    const Bytes frame = nav::pack(sample_route("cut me", 3));
    for (std::size_t keep = 0; keep < frame.size(); ++keep) {
        const Bytes part(frame.begin(), frame.begin() + static_cast<std::ptrdiff_t>(keep));
        CHECK(throws<pack::Truncated>([&] { nav::unpack(part); }));
    }
    CHECK(nav::unpack(frame).name == "cut me");
}

TEST(checksum_and_payload_size_are_binding) {
    pack::Writer body;
    nav::write_route(body, sample_route("sized", 4));
    Bytes padded = body.bytes();
    padded.push_back(0);
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame_of(2, padded)); }));
    Bytes frame = frame_of(2, body.bytes());
    CHECK(nav::unpack(frame) == sample_route("sized", 4));
    frame.back() ^= 0x01;
    CHECK(throws<pack::Malformed>([&] { nav::unpack(frame); }));
    Bytes v1_with_revision = frame_of(1, body.bytes());
    CHECK(throws<pack::Malformed>([&] { nav::unpack(v1_with_revision); }));
}

TEST_MAIN
