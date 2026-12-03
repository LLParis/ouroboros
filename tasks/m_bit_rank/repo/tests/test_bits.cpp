#include <cstddef>

#include "bit_seq.hpp"
#include "mini_test.hpp"

TEST(pushed_bits_read_back) {
    BitSeq s;
    for (int i = 0; i < 100; ++i) s.push_back(i % 3 == 0);
    CHECK_EQ(s.size(), std::size_t(100));
    for (std::size_t i = 0; i < 100; ++i) CHECK_EQ(s.get(i), i % 3 == 0);
    CHECK_EQ(s.count(), std::size_t(34));
}

TEST(set_and_clear_single_bits) {
    BitSeq s(70);
    s.set(0, true);
    s.set(64, true);
    s.set(69, true);
    CHECK_EQ(s.count(), std::size_t(3));
    s.set(64, false);
    CHECK_EQ(s.count(), std::size_t(2));
    CHECK(s.get(69));
    CHECK(!s.get(64));
    CHECK(!s.get(1));
}

TEST(rank_inside_the_sequence) {
    BitSeq s(200);
    for (std::size_t i = 0; i < 200; i += 7) s.set(i, true);
    CHECK_EQ(s.rank1(0), std::size_t(0));
    CHECK_EQ(s.rank1(1), std::size_t(1));
    CHECK_EQ(s.rank1(65), std::size_t(10));
    CHECK_EQ(s.rank1(100), std::size_t(15));
    CHECK_EQ(s.rank0(100), std::size_t(85));
}

TEST(select_zero_skips_the_ones) {
    BitSeq s(10);
    s.set(0, true);
    s.set(1, true);
    s.set(3, true);
    CHECK_EQ(*s.select0(0), std::size_t(2));
    CHECK_EQ(*s.select0(1), std::size_t(4));
    CHECK_EQ(*s.select0(6), std::size_t(9));
}

TEST(flip_a_full_word) {
    BitSeq s(64);
    s.set(1, true);
    s.flip_all();
    CHECK_EQ(s.count(), std::size_t(63));
    CHECK(!s.get(1));
    CHECK(s.get(0));
    CHECK(s.get(63));
}

TEST(resize_grows_with_zero_bits) {
    BitSeq s;
    for (int i = 0; i < 3; ++i) s.push_back(true);
    s.resize(130);
    CHECK_EQ(s.size(), std::size_t(130));
    CHECK_EQ(s.count(), std::size_t(3));
    CHECK(s.get(2));
    CHECK(!s.get(3));
    CHECK(!s.get(129));
}

TEST(select_finds_ones_in_later_words) {
    BitSeq s(200);
    s.set(3, true);
    s.set(69, true);
    s.set(130, true);
    CHECK_EQ(*s.select1(0), std::size_t(3));
    CHECK_EQ(*s.select1(1), std::size_t(69));
    CHECK_EQ(*s.select1(2), std::size_t(130));
    CHECK(!s.select1(3).has_value());
}

TEST(rank_at_the_end_of_full_words) {
    BitSeq s(128);
    s.set(5, true);
    s.set(64, true);
    s.set(127, true);
    CHECK_EQ(s.rank1(64), std::size_t(1));
    CHECK_EQ(s.rank1(128), std::size_t(3));
    CHECK_EQ(s.rank0(128), std::size_t(125));
}

TEST_MAIN

