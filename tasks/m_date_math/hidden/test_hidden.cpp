#include <random>

#include "date.hpp"
#include "mini_test.hpp"

static bool leap(long long y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static int month_len(long long y, int m) {
    static const int len[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && leap(y) ? 29 : len[m - 1];
}
static long long floor_div(long long a, long long b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }

// Reference: whole 400-year cycles of 146097 days from 1970, then year by year.
static long long ref_days(Date d) {
    long long k = floor_div(d.year - 1970LL, 400);
    long long days = k * 146097;
    for (long long y = 1970 + 400 * k; y < d.year; ++y) days += leap(y) ? 366 : 365;
    for (int m = 1; m < d.month; ++m) days += month_len(d.year, m);
    return days + d.day - 1;
}

static Date random_date(std::mt19937& gen, int span) {
    int y = static_cast<int>(gen() % (2 * span + 1)) - span;
    int m = static_cast<int>(gen() % 12) + 1;
    int d = static_cast<int>(gen() % month_len(y, m)) + 1;
    return {y, m, d};
}

TEST(every_day_from_1500_to_2500_round_trips) {
    long long start = to_days({1500, 1, 1}), stop = to_days({2500, 12, 31});
    CHECK_EQ(start, ref_days({1500, 1, 1}));
    Date expect{1500, 1, 1};
    for (long long z = start; z <= stop; ++z) {
        Date got = from_days(z);
        CHECK(got == expect);
        CHECK_EQ(to_days(got), z);
        if (++expect.day > month_len(expect.year, expect.month)) {
            expect.day = 1;
            if (++expect.month > 12) { expect.month = 1; ++expect.year; }
        }
    }
}

TEST(years_around_zero) {
    CHECK_EQ(to_days({0, 3, 1}), -719468LL);
    CHECK_EQ(to_days({0, 2, 29}), -719469LL);
    CHECK_EQ(to_days({0, 1, 1}) - to_days({-1, 12, 31}), 1LL);
    CHECK_EQ(to_days({-1, 3, 1}), ref_days({-1, 3, 1}));
    CHECK(from_days(to_days({-401, 2, 28})) == (Date{-401, 2, 28}));
    CHECK(from_days(to_days({-400, 2, 29})) == (Date{-400, 2, 29}));
    CHECK(is_leap(-400) && !is_leap(-100) && is_leap(-4) && is_leap(0));
}

TEST(random_dates_match_reference) {
    std::mt19937 gen(3);
    for (int i = 0; i < 20000; ++i) {
        Date d = random_date(gen, 1000000);
        long long z = to_days(d);
        CHECK_EQ(z, ref_days(d));
        CHECK(from_days(z) == d);
    }
}

TEST(weekdays_step_by_one) {
    std::mt19937 gen(4);
    for (int i = 0; i < 20000; ++i) {
        Date d = random_date(gen, 1000000);
        int w = weekday(d);
        CHECK(w >= 0 && w <= 6);
        Date next = from_days(to_days(d) + 1);
        CHECK_EQ(weekday(next), (w + 1) % 7);
        long long gap = ref_days(d);
        CHECK_EQ(w, static_cast<int>(((gap + 3) % 7 + 7) % 7));
    }
}

TEST(add_months_matches_month_by_month_walk) {
    std::mt19937 gen(5);
    for (int i = 0; i < 4000; ++i) {
        Date d = random_date(gen, 3000);
        int n = static_cast<int>(gen() % 6001) - 3000;
        long long y = d.year;
        int m = d.month;
        for (int k = 0; k < (n < 0 ? -n : n); ++k) {
            m += n < 0 ? -1 : 1;
            if (m == 0) { m = 12; --y; }
            if (m == 13) { m = 1; ++y; }
        }
        Date want{static_cast<int>(y), m, d.day < month_len(y, m) ? d.day : month_len(y, m)};
        CHECK(add_months(d, n) == want);
    }
    CHECK(add_months({-1, 1, 31}, -1) == (Date{-2, 12, 31}));
    CHECK(add_months({0, 3, 31}, -1) == (Date{0, 2, 29}));
}

TEST(extreme_years) {
    Date lo{-1000000, 1, 1}, hi{1000000, 12, 31};
    CHECK_EQ(to_days(lo), ref_days(lo));
    CHECK_EQ(to_days(hi), ref_days(hi));
    CHECK(from_days(to_days(lo)) == lo);
    CHECK(from_days(to_days(hi)) == hi);
    CHECK_EQ(days_between(lo, hi), ref_days(hi) - ref_days(lo));
}

TEST_MAIN
