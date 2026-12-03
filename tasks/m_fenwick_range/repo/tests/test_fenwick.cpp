#include <cstdint>
#include <stdexcept>
#include <vector>

#include "fenwick.hpp"
#include "mini_test.hpp"

template <typename F>
static bool throws_out_of_range(F&& call) {
    try {
        call();
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

static Fenwick counting(std::size_t n) {
    Fenwick f(n);
    for (std::size_t i = 0; i < n; ++i) f.add(i, static_cast<std::int64_t>(i + 1));
    return f;
}

TEST(point_updates_and_prefix_sums) {
    Fenwick f(10);
    f.add(0, 5);
    f.add(3, 2);
    f.add(9, 7);
    CHECK_EQ(f.prefix_sum(0), std::int64_t(0));
    CHECK_EQ(f.prefix_sum(1), std::int64_t(5));
    CHECK_EQ(f.prefix_sum(4), std::int64_t(7));
    CHECK_EQ(f.prefix_sum(9), std::int64_t(7));
    CHECK_EQ(f.prefix_sum(10), std::int64_t(14));
}

TEST(negative_deltas) {
    Fenwick f(10);
    f.add(4, 10);
    f.add(4, -3);
    f.add(2, -5);
    CHECK_EQ(f.prefix_sum(3), std::int64_t(-5));
    CHECK_EQ(f.prefix_sum(5), std::int64_t(2));
    CHECK_EQ(f.prefix_sum(10), std::int64_t(2));
}

TEST(lower_bound_finds_where_a_total_is_reached) {
    Fenwick f(10);
    f.add(0, 2);
    f.add(2, 3);
    f.add(5, 4);
    CHECK_EQ(f.lower_bound(1), std::size_t(0));
    CHECK_EQ(f.lower_bound(2), std::size_t(0));
    CHECK_EQ(f.lower_bound(3), std::size_t(2));
    CHECK_EQ(f.lower_bound(5), std::size_t(2));
    CHECK_EQ(f.lower_bound(6), std::size_t(5));
    CHECK_EQ(f.lower_bound(9), std::size_t(5));
    CHECK_EQ(f.lower_bound(10), std::size_t(10));
}

TEST(bad_arguments_throw) {
    Fenwick f(10);
    CHECK(throws_out_of_range([&] { f.add(99, 1); }));
    CHECK(throws_out_of_range([&] { f.at(10); }));
    CHECK(throws_out_of_range([&] { f.range_sum(4, 2); }));
    CHECK_EQ(f.prefix_sum(10), std::int64_t(0));
}

TEST(built_from_values_matches_the_values) {
    const std::vector<std::int64_t> values = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3};
    Fenwick f(values);
    CHECK_EQ(f.size(), std::size_t(10));
    CHECK_EQ(f.prefix_sum(5), std::int64_t(14));
    CHECK_EQ(f.prefix_sum(8), std::int64_t(31));
    CHECK_EQ(f.prefix_sum(10), std::int64_t(39));
}

TEST(range_sums_are_half_open) {
    Fenwick f = counting(6);
    CHECK_EQ(f.range_sum(2, 5), std::int64_t(12));
    CHECK_EQ(f.range_sum(1, 2), std::int64_t(2));
    CHECK_EQ(f.range_sum(3, 3), std::int64_t(0));
    CHECK_EQ(f.range_sum(4, 6), std::int64_t(11));
}

TEST(at_and_assign) {
    Fenwick f = counting(6);
    CHECK_EQ(f.at(3), std::int64_t(4));
    f.assign(3, 10);
    CHECK_EQ(f.at(3), std::int64_t(10));
    CHECK_EQ(f.at(2), std::int64_t(3));
    CHECK_EQ(f.prefix_sum(6), std::int64_t(27));
}

TEST_MAIN

