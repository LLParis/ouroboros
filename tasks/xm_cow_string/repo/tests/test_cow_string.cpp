#include <stdexcept>
#include <string>
#include <utility>

#include "cow_string.hpp"
#include "mini_test.hpp"

TEST(a_string_holds_its_text) {
    {
        CowString s("hello, copy on write");
        CHECK(s.view() == "hello, copy on write");
        CHECK_EQ(s.size(), std::size_t(20));
        CHECK_EQ(s.capacity(), std::size_t(20));
        CHECK_EQ(s.use_count(), std::size_t(1));
        CowString none;
        CHECK(none.empty());
        CHECK_EQ(none.use_count(), std::size_t(0));
    }
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST(copies_share_one_buffer) {
    {
        CowString a("shared text");
        std::size_t before = sb_allocations();
        CowString b(a);
        CowString c;
        c = b;
        CHECK_EQ(sb_allocations(), before);
        CHECK_EQ(a.use_count(), std::size_t(3));
        CHECK(c.view() == "shared text");
        CHECK(a.view().data() == c.view().data());
    }
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST(a_substring_outlives_its_source) {
    CowString part;
    {
        CowString whole("the whole string, of which a part survives");
        part = whole.substr(4, 5);
        CHECK_EQ(whole.use_count(), std::size_t(2));
    }
    CHECK(part.view() == "whole");
    CHECK_EQ(part.use_count(), std::size_t(1));
    part.clear();
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST(writing_to_a_copy_leaves_the_original) {
    CowString a("original");
    CowString b(a);
    b.set_char(0, 'O');
    CHECK(a.view() == "original");
    CHECK(b.view() == "Original");
    CHECK_EQ(a.use_count(), std::size_t(1));
    CHECK_EQ(b.use_count(), std::size_t(1));
    CHECK_EQ(b.capacity(), std::size_t(8));
}

TEST(writing_to_a_substring) {
    CowString a("0123456789");
    CowString mid = a.substr(3, 4);
    mid.set_char(1, 'x');
    CHECK(mid.view() == "3x56");
    CHECK(a.view() == "0123456789");
    bool threw = false;
    try { mid.set_char(4, '!'); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
}

TEST(append_grows_the_string) {
    CowString a("abc");
    a.append("def");
    CHECK(a.view() == "abcdef");
    CHECK_EQ(a.capacity(), std::size_t(6));
    a.append("g");
    CHECK_EQ(a.capacity(), std::size_t(12));
    std::size_t before = sb_allocations();
    a.append("hijkl");
    CHECK_EQ(sb_allocations(), before);
    CHECK(a.view() == "abcdefghijkl");
    CowString b(a);
    b.append("!");
    CHECK(a.view() == "abcdefghijkl");
    CHECK(b.view() == "abcdefghijkl!");
}

TEST(move_leaves_the_source_empty) {
    CowString a("moving along");
    CowString b(std::move(a));
    CHECK(b.view() == "moving along");
    CHECK_EQ(a.size(), std::size_t(0));
    CHECK_EQ(a.use_count(), std::size_t(0));
    CowString c;
    c = std::move(b);
    CHECK(c.view() == "moving along");
    CHECK_EQ(c.use_count(), std::size_t(1));
    CHECK_EQ(b.use_count(), std::size_t(0));
}

TEST(truncate_and_reserve) {
    CowString a("truncate me");
    a.truncate(8);
    CHECK(a.view() == "truncate");
    a.truncate(100);
    CHECK_EQ(a.size(), std::size_t(8));
    a.reserve(64);
    CHECK_EQ(a.capacity(), std::size_t(64));
    CHECK(a.view() == "truncate");
    a.truncate(0);
    CHECK_EQ(a.use_count(), std::size_t(0));
    CHECK_EQ(a.capacity(), std::size_t(0));
}

TEST_MAIN

