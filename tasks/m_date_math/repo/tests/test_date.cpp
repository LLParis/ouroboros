#include "date.hpp"
#include "mini_test.hpp"

static bool same(Date a, Date b) { return a == b; }

TEST(epoch_and_known_days) {
    CHECK_EQ(to_days({1970, 1, 1}), 0LL);
    CHECK_EQ(to_days({2000, 3, 1}), 11017LL);
    CHECK(same(from_days(11017), {2000, 3, 1}));
    CHECK(same(from_days(-1), {1969, 12, 31}));
}

TEST(leap_years) {
    CHECK(is_leap(2000));
    CHECK(!is_leap(1900));
    CHECK(is_leap(2024));
    CHECK_EQ(days_in_month(2024, 2), 29);
    CHECK_EQ(days_in_month(2100, 2), 28);
}

TEST(days_between_dates) {
    CHECK_EQ(days_between({2024, 1, 1}, {2024, 12, 31}), 365LL);
    CHECK_EQ(days_between({2024, 3, 1}, {2023, 3, 1}), -366LL);
}

TEST(add_months_clamps_the_day) {
    CHECK(same(add_months({2024, 1, 31}, 1), {2024, 2, 29}));
    CHECK(same(add_months({2023, 1, 31}, 1), {2023, 2, 28}));
    CHECK(same(add_months({2024, 11, 30}, 3), {2025, 2, 28}));
}

TEST(weekdays) {
    CHECK_EQ(weekday({1970, 1, 1}), 3);
    CHECK_EQ(weekday({2000, 1, 1}), 5);
    CHECK_EQ(weekday({1969, 12, 31}), 2);
    CHECK_EQ(weekday({1969, 12, 25}), 3);
}

TEST(add_months_backwards) {
    CHECK(same(add_months({2024, 3, 31}, -1), {2024, 2, 29}));
    CHECK(same(add_months({2024, 1, 15}, -1), {2023, 12, 15}));
    CHECK(same(add_months({2024, 1, 15}, -25), {2021, 12, 15}));
}

TEST_MAIN

