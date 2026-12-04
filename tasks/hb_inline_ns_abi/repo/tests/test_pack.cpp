#include <string>
#include <type_traits>
#include <vector>

#include "mini_test.hpp"
#include "pack/pack.hpp"

using Tags = std::vector<std::string>;

TEST(the_default_version_is_v2) {
    CHECK((std::is_same_v<pack::Record, pack::v2::Record>));
    CHECK_EQ(pack::version(), 2);
    CHECK_EQ(pack::v2::version(), 2);
}

TEST(v1_is_reachable_by_name) {
    CHECK_EQ(pack::v1::version(), 1);
    CHECK(pack::v1::encode(pack::v1::Record{3, "bo"}) == "3:bo");
}

TEST(v2_text_of_a_record) {
    CHECK(pack::encode(pack::Record{7, "ann", {"x", "y"}}) == "7;ann;x,y");
    CHECK(pack::encode(pack::Record{8, "cy", {"solo"}}) == "8;cy;solo");
}

TEST(v2_decode_reads_v2_text) {
    const pack::Record record = pack::decode("12;dora;red,green,blue");
    CHECK_EQ(record.id, 12);
    CHECK(record.name == "dora");
    CHECK(record.tags == (Tags{"red", "green", "blue"}));
}

TEST(v2_round_trip) {
    const pack::Record record{41, "eve", {"a", "bb"}};
    CHECK(pack::decode(pack::encode(record)) == record);
}

TEST(v1_decode_reads_v1_text) {
    const pack::v1::Record record = pack::v1::decode("5:fay");
    CHECK_EQ(record.id, 5);
    CHECK(record.name == "fay");
}

TEST(v2_encode_all_writes_lines) {
    const std::vector<pack::Record> records{{1, "a", {"t"}}, {2, "b", {"u", "v"}}};
    CHECK(pack::encode_all(records) == "1;a;t\n2;b;u,v\n");
}

TEST(downgrade_keeps_id_and_name) {
    const pack::v1::Record old = pack::v2::downgrade(pack::Record{9, "gus", {"x"}});
    CHECK_EQ(old.id, 9);
    CHECK(old.name == "gus");
}

TEST(a_v1_record_converts_to_v2) {
    const pack::v1::Record old{6, "hal"};
    const pack::Record now = old;
    CHECK(now.tags.empty());
    CHECK(pack::encode(old) == "6;hal;");
}

TEST_MAIN
