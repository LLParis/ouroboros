#include <string>
#include <vector>

#include "dial.hpp"
#include "mini_test.hpp"

int clamp_in_second(int raw);
std::string suffixes_in_second();
int average_in_second(const std::vector<int>& raw);

TEST(percent_rounds_down) {
    CHECK_EQ(percent_full(2, 3), 66);
    CHECK_EQ(percent_full(1, 8), 12);
    CHECK_EQ(percent_full(199, 200), 99);
    CHECK_EQ(percent_full(999, 1000), 99);
}

TEST(only_a_full_tank_reads_100) {
    for (int used = 0; used < 7; ++used) CHECK(percent_full(used, 7) < 100);
    CHECK_EQ(percent_full(7, 7), 100);
    CHECK_EQ(percent_full(6, 7), 85);
}

TEST(average_halves_go_up) {
    CHECK_EQ(average_reading({1, 2}), 2);
    CHECK_EQ(average_reading({0, 1}), 1);
    CHECK_EQ(average_reading({3, 4}), 4);
    CHECK_EQ(average_reading({1, 2, 2}), 2);
    CHECK_EQ(average_reading({1, 1, 2}), 1);
}

TEST(average_clamps_each_reading) {
    CHECK_EQ(average_reading({-10, 300, 50}), 50);
    CHECK_EQ(average_reading({101, 100, 99, 99}), 100);
}

TEST(header_shared_by_units) {
    CHECK_EQ(clamp_in_second(-1), clamp_reading(-1));
    CHECK_EQ(clamp_in_second(101), 100);
    CHECK(suffixes_in_second() == "C/bar/");
    CHECK_EQ(average_in_second({7, 8}), 8);
}

TEST(suffix_for_other_types) {
    CHECK(unit_suffix<float>() == "");
    CHECK(unit_suffix<std::string>() == "");
    CHECK(unit_suffix<int>() == "C");
    CHECK(unit_suffix<double>() == "bar");
}

TEST(both_rules_in_one_program) {
    CHECK_EQ(average_reading({66, 67}), 67);
    CHECK_EQ(percent_full(667, 1000), 66);
    CHECK_EQ(average_reading({5}), 5);
    CHECK_EQ(percent_full(5, 10), 50);
}

TEST_MAIN
