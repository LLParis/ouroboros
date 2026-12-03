#include <string>
#include <vector>

#include "mini_test.hpp"
#include "parcel.hpp"

TEST(stage_names) {
    CHECK(stage_name(Stage::Received) == "received");
    CHECK(stage_name(Stage::InTransit) == "in transit");
    CHECK(stage_name(Stage::Returned) == "returned");
    CHECK(stage_name(Stage::Held) == "held");
}

TEST(final_stages) {
    CHECK(is_final(Stage::Delivered));
    CHECK(is_final(Stage::Returned));
    CHECK(!is_final(Stage::Received));
    CHECK(!is_final(Stage::InTransit));
}

TEST(next_stage_chain) {
    CHECK(next_stage(Stage::Received) == Stage::Sorted);
    CHECK(next_stage(Stage::Sorted) == Stage::InTransit);
    CHECK(next_stage(Stage::InTransit) == Stage::Delivered);
    CHECK(next_stage(Stage::Delivered) == Stage::Delivered);
}

TEST(max_days_by_stage) {
    CHECK_EQ(max_days(Stage::Received), 1);
    CHECK_EQ(max_days(Stage::Sorted), 2);
    CHECK_EQ(max_days(Stage::InTransit), 5);
    CHECK_EQ(max_days(Stage::Delivered), 0);
}

TEST(postage_by_weight) {
    CHECK_EQ(postage_cents(0, false), 250);
    CHECK_EQ(postage_cents(25, false), 253);
    CHECK_EQ(postage_cents(100, false), 260);
}

TEST(lanes_fill_up) {
    CHECK(has_room({1, 2}, 3));
    CHECK(!has_room({1, 2, 3}, 3));
    const std::vector<Stage> stages = {Stage::Sorted, Stage::Held, Stage::Sorted};
    CHECK_EQ(count_at(stages, Stage::Sorted), 2);
    CHECK_EQ(count_at(stages, Stage::Delivered), 0);
}

TEST(last_over_finds_the_last_one) {
    CHECK_EQ(last_over({100, 900, 100, 700, 50}, 500), 3);
    CHECK_EQ(last_over({100, 200, 800}, 500), 2);
    CHECK_EQ(last_over({100, 200}, 500), -1);
}

TEST_MAIN
