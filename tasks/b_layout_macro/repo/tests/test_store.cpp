#include "store.hpp"
#include "wire.hpp"
#include "mini_test.hpp"

TEST(fields_roundtrip) {
    Store s;
    s.add(1001, 7, 2.5);
    const Record* r = s.find(1001);
    CHECK(r != nullptr);
    CHECK_EQ(r->id, std::uint64_t(1001));
    CHECK_EQ(r->kind, std::uint16_t(7));
    CHECK_EQ(r->tag_count, std::uint32_t(0));
    CHECK_EQ(r->score, 2.5);
}

TEST(records_view_walks_every_entry) {
    Store s;
    for (std::uint64_t i = 0; i < 5; ++i) s.add(i, 1, 0.5 * static_cast<double>(i));
    CHECK_EQ(s.records().size(), std::size_t(5));
    CHECK_EQ(s.records()[4].id, std::uint64_t(4));
    CHECK_EQ(s.records()[3].score, 1.5);
}

TEST(eight_tags_fit) {
    Store s;
    s.add(1, 1, 1.0);
    for (std::uint32_t t = 0; t < 8; ++t) CHECK(s.add_tag(1, 100 + t));
    CHECK(!s.add_tag(1, 999));
    CHECK_EQ(s.find(1)->tag_count, std::uint32_t(8));
    CHECK_EQ(s.find(1)->tags[7], std::uint32_t(107));
}

TEST(tag_index_finds_records) {
    Store s;
    s.add(10, 1, 1.0);
    s.add(20, 1, 1.0);
    s.add(30, 1, 1.0);
    s.add_tag(10, 5);
    s.add_tag(30, 6);
    s.add_tag(30, 5);
    CHECK(ids_with_tag(s, 5) == (std::vector<std::uint64_t>{10, 30}));
}

TEST(total_score_adds_up) {
    Store s;
    s.add(1, 1, 1.5);
    s.add(2, 1, 2.0);
    s.add(3, 1, 0.25);
    CHECK_EQ(total_score(s), 3.75);
}

TEST(wire_header_is_seven_bytes) {
    CHECK_EQ(sizeof(WireHeader), std::size_t(7));
    const std::string h = encode_header(0x01020304);
    CHECK_EQ(h.size(), std::size_t(7));
    CHECK_EQ(static_cast<int>(h[0]), 2);
    CHECK_EQ(static_cast<int>(h[1]), 4);
    CHECK_EQ(static_cast<int>(h[4]), 1);
}

TEST(packet_holds_id_and_score) {
    Store s;
    const Record& r = s.add(0x0102030405060708ull, 1, 1.0);
    const std::string p = packet_for(r);
    CHECK_EQ(p.size(), std::size_t(23));
    CHECK_EQ(static_cast<int>(p[7]), 8);
    CHECK_EQ(static_cast<int>(p[14]), 1);
}

TEST_MAIN
