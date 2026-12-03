#include "mini_test.hpp"
#include "weighted_dsu.hpp"

TEST(chain_of_facts) {
    WeightedDsu u(4);
    CHECK(u.relate(0, 1, 5));
    CHECK(u.relate(1, 2, 3));
    CHECK_EQ(*u.diff(0, 2), 8LL);
    CHECK_EQ(*u.diff(2, 0), -8LL);
    CHECK(!u.diff(0, 3).has_value());
}

TEST(contradiction_is_rejected) {
    WeightedDsu u(3);
    CHECK(u.relate(0, 1, 2));
    CHECK(u.relate(1, 2, 2));
    CHECK(u.relate(0, 2, 4));
    CHECK(!u.relate(0, 2, 5));
    CHECK_EQ(*u.diff(0, 2), 4LL);
}

TEST(counts_sets_and_sizes) {
    WeightedDsu u(6);
    u.relate(0, 1, 1);
    u.relate(2, 3, 1);
    u.relate(1, 3, 1);
    CHECK_EQ(u.sets(), std::size_t(3));
    CHECK_EQ(u.set_size(2), std::size_t(4));
    CHECK_EQ(u.set_size(5), std::size_t(1));
}

TEST(lone_element_joins_a_bigger_set) {
    WeightedDsu u(4);
    u.relate(0, 1, 10);
    CHECK(u.relate(2, 0, 7));
    CHECK_EQ(*u.diff(2, 0), 7LL);
    CHECK_EQ(*u.diff(2, 1), 17LL);
}

TEST(two_pairs_joined) {
    WeightedDsu u(4);
    u.relate(0, 1, 1);
    u.relate(2, 3, 2);
    u.relate(1, 3, 10);
    CHECK_EQ(*u.diff(3, 0), -11LL);
    CHECK_EQ(*u.diff(2, 0), -9LL);
    CHECK_EQ(*u.diff(2, 1), -8LL);
}

TEST_MAIN

