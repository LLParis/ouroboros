#include "store.hpp"
#include "wire.hpp"
#include "clients.hpp"
#include "mini_test.hpp"

TEST(every_unit_agrees_on_record) {
    const Layout here = LAYOUT_OF_RECORD;
    CHECK(here == layout_a());
    CHECK(here == layout_b());
    CHECK(here == layout_c());
}

TEST(records_cross_units) {
    Store s;
    fill_via_a(s);
    CHECK_EQ(s.find(77)->kind, std::uint16_t(3));
    CHECK_EQ(score_via_a(s, 1), 5.5);
    CHECK_EQ(last_tag_via_b(s, 1), std::uint32_t(207));
}

TEST(library_sees_client_records) {
    Store s;
    fill_via_a(s);
    CHECK(ids_with_tag(s, 203) == std::vector<std::uint64_t>{88});
    CHECK_EQ(total_score(s), 10.0);
}

TEST(capacity_is_eight_without_extra_flags) {
    Store s;
    fill_via_a(s);
    CHECK_EQ(s.find(88)->tag_count, std::uint32_t(8));
    CHECK(!s.add_tag(88, 1));
    CHECK(s.add_tag(77, 1));
}

TEST(wire_header_size) { CHECK_EQ(sizeof(WireHeader), std::size_t(7)); }

TEST(wire_trailer_size) { CHECK_EQ(trailer_size_c(), std::size_t(6)); }

TEST(packet_bytes) {
    Store s;
    const Record& r = s.add(0x1112131415161718ull, 2, 1.0);
    const std::string p = packet_for(r);
    CHECK_EQ(p.size(), std::size_t(23));
    CHECK_EQ(static_cast<int>(p[1]), 16);
    CHECK_EQ(static_cast<unsigned char>(p[5]), (16 ^ 0xBEEF) & 0xFF);
    CHECK_EQ(static_cast<int>(p[7]), 0x18);
}

TEST_MAIN
