#include <vector>

#include "interval_set.hpp"
#include "mini_test.hpp"

using Ranges = std::vector<IntervalSet::Range>;

TEST(overlapping_adds_merge) {
    IntervalSet s;
    s.add(1, 3);
    s.add(5, 8);
    s.add(2, 6);
    CHECK(s.ranges() == (Ranges{{1, 8}}));
    s.add(20, 30);
    s.add(0, 2);
    CHECK(s.ranges() == (Ranges{{0, 8}, {20, 30}}));
    CHECK_EQ(s.count(), 18ULL);
}

TEST(lookups) {
    IntervalSet s;
    s.add(10, 20);
    s.add(30, 40);
    CHECK(s.contains(10));
    CHECK(!s.contains(20));
    CHECK_EQ(*s.next_at_or_after(21), 30LL);
    CHECK(!s.next_at_or_after(40).has_value());
}

TEST(remove_trims_and_splits) {
    IntervalSet s;
    s.add(0, 10);
    s.remove(3, 5);
    CHECK(s.ranges() == (Ranges{{0, 3}, {5, 10}}));
    s.remove(-5, 1);
    s.remove(9, 50);
    CHECK(s.ranges() == (Ranges{{1, 3}, {5, 9}}));
}

TEST(many_ranges_then_a_wide_add) {
    IntervalSet s;
    for (long long i = 0; i < 64; ++i) s.add(i * 10, i * 10 + 5);
    s.add(52, 118);
    CHECK_EQ(s.ranges().size(), std::size_t(58));
    CHECK(s.contains(100));
    CHECK(!s.contains(125));
}

TEST(punching_holes) {
    IntervalSet s;
    s.add(0, 1000);
    for (long long i = 1; i < 100; ++i) s.remove(i * 10, i * 10 + 1);
    CHECK_EQ(s.ranges().size(), std::size_t(100));
    CHECK_EQ(s.count(), 901ULL);
}

TEST_MAIN

