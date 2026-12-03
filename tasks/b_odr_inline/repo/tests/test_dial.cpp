#include <string>
#include <vector>

#include "dial.hpp"
#include "mini_test.hpp"

TEST(clamp_limits) {
    CHECK_EQ(clamp_reading(-5), 0);
    CHECK_EQ(clamp_reading(150), 100);
    CHECK_EQ(clamp_reading(42), 42);
}

TEST(suffix_by_type) {
    CHECK(unit_suffix<int>() == "C");
    CHECK(unit_suffix<double>() == "bar");
    CHECK(unit_suffix<long>() == "");
}

TEST(average_of_readings) {
    CHECK_EQ(average_reading({10, 20, 30}), 20);
    CHECK_EQ(average_reading({40, 41}), 41);
}

TEST(average_clamps_first) { CHECK_EQ(average_reading({-50, 150}), 50); }

TEST(average_of_nothing) { CHECK_EQ(average_reading({}), 0); }

TEST(percent_of_capacity) {
    CHECK_EQ(percent_full(50, 200), 25);
    CHECK_EQ(percent_full(30, 40), 75);
    CHECK_EQ(percent_full(1, 3), 33);
    CHECK_EQ(percent_full(0, 7), 0);
    CHECK_EQ(percent_full(7, 7), 100);
}

TEST_MAIN
