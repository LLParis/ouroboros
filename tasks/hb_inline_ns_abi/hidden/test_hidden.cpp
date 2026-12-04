#include <string>
#include <type_traits>
#include <vector>

#include "mini_test.hpp"
#include "old_client.hpp"
#include "pack/pack.hpp"

using Tags = std::vector<std::string>;

TEST(v1_encode_all_writes_v1_lines) {
    const std::vector<pack::v1::Record> records{{1, "ann"}, {2, "bo"}};
    CHECK(pack::v1::encode_all(records) == "1:ann\n2:bo\n");
}

TEST(a_unit_can_select_v1) {
    CHECK(old_record_is_v1());
    CHECK_EQ(old_version(), 1);
}

TEST(a_v1_unit_writes_v1_text) {
    CHECK(old_encode(4, "dee") == "4:dee");
    CHECK(old_encode_all_two(3, "x") == "3:x\n4:xx\n");
}

TEST(a_v1_unit_round_trips_v1_text) {
    CHECK(old_round_trip("9:a:b") == "9:a:b");
    CHECK(old_round_trip("-2:neg") == "-2:neg");
}

TEST(both_selections_in_one_program) {
    CHECK(old_encode(1, "x") == "1:x");
    CHECK(pack::encode(pack::Record{1, "x"}) == "1;x;");
    CHECK_EQ(old_version(), 1);
    CHECK_EQ(pack::version(), 2);
    CHECK(old_record_as_v2(2, "q") == "2;q;");
}

TEST(v1_names_may_contain_colons) {
    const pack::v1::Record record = pack::v1::decode("12:a:b:c");
    CHECK_EQ(record.id, 12);
    CHECK(record.name == "a:b:c");
    CHECK(pack::v1::decode(pack::v1::encode(pack::v1::Record{7, "::"})) == (pack::v1::Record{7, "::"}));
}

TEST(v2_decode_reads_v1_text) {
    CHECK(pack::decode("5:ann") == (pack::Record{5, "ann"}));
    CHECK(pack::decode("6:x:y") == (pack::Record{6, "x:y"}));
    CHECK(pack::v2::decode("-3:z").tags.empty());
    CHECK_EQ(pack::v2::decode("-3:z").id, -3);
}

TEST(v2_record_without_tags_round_trips) {
    CHECK(pack::decode("3;bob;").tags.empty());
    const pack::Record bare{3, "bob"};
    CHECK(pack::decode(pack::encode(bare)) == bare);
}

TEST(v2_names_may_contain_colons_and_commas) {
    const pack::Record record = pack::decode("8;a:b,c;t1,t2");
    CHECK_EQ(record.id, 8);
    CHECK(record.name == "a:b,c");
    CHECK(record.tags == (Tags{"t1", "t2"}));
}

TEST(encode_all_of_nothing_is_empty) {
    CHECK(pack::v1::encode_all({}) == "");
    CHECK(pack::v2::encode_all({}) == "");
}

TEST(downgrade_then_v1_text) {
    CHECK(pack::v1::encode(pack::v2::downgrade(pack::Record{5, "z", {"a", "b"}})) == "5:z");
    const pack::v1::Record old{11, "k:l"};
    CHECK(pack::v2::downgrade(old) == old);
}

TEST(negative_ids_in_both_versions) {
    CHECK(pack::v1::decode("-4:neg") == (pack::v1::Record{-4, "neg"}));
    CHECK(pack::decode("-4;n;a") == (pack::Record{-4, "n", {"a"}}));
}

TEST(many_records_round_trip_line_by_line) {
    std::vector<pack::Record> records;
    for (int i = 0; i < 12; ++i) {
        Tags tags;
        for (int t = 0; t < i % 4; ++t) tags.push_back("t" + std::to_string(t * i));
        records.emplace_back(i * 7 - 20, "n:" + std::to_string(i) + ",x", tags);
    }
    const std::string text = pack::encode_all(records);
    std::vector<pack::Record> back;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        back.push_back(pack::decode(text.substr(start, end - start)));
        start = end + 1;
    }
    CHECK(back == records);
}

TEST(v1_round_trip_through_v2_conversion) {
    const pack::v1::Record old{21, "w:v"};
    const pack::Record now = old;
    CHECK(pack::decode(pack::encode(now)) == now);
    CHECK(pack::decode(pack::v1::encode(old)) == now);
    CHECK(pack::v2::downgrade(pack::decode(pack::v1::encode(old))) == old);
}

TEST_MAIN
