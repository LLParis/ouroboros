#include <stdexcept>
#include <string>

#include "gap_buffer.hpp"
#include "mini_test.hpp"

TEST(typing_at_the_end) {
    GapBuffer g;
    g.insert("hello");
    g.insert(" world");
    CHECK_EQ(g.text(), std::string("hello world"));
    CHECK_EQ(g.size(), std::size_t(11));
    CHECK_EQ(g.cursor(), std::size_t(11));
}

TEST(typing_in_the_middle) {
    GapBuffer g(32);
    g.insert("held");
    g.move_to(3);
    g.insert("lo wor");
    CHECK_EQ(g.text(), std::string("hello word"));
    CHECK_EQ(g.cursor(), std::size_t(9));
    g.move_by(-9);
    g.move_by(2);
    g.insert("-");
    CHECK_EQ(g.text(), std::string("he-llo word"));
}

TEST(backspace_and_delete) {
    GapBuffer g;
    g.insert("abcdef");
    g.move_to(3);
    CHECK_EQ(g.erase_before(2), std::size_t(2));
    CHECK_EQ(g.text(), std::string("adef"));
    CHECK_EQ(g.erase_after(1), std::size_t(1));
    CHECK_EQ(g.text(), std::string("aef"));
    CHECK_EQ(g.cursor(), std::size_t(1));
    CHECK_EQ(g.size(), std::size_t(3));
}

TEST(grows_past_the_first_capacity) {
    GapBuffer g(4);
    std::string want;
    for (int i = 0; i < 50; ++i) {
        g.insert("xy");
        want += "xy";
    }
    CHECK_EQ(g.size(), std::size_t(100));
    CHECK(g.capacity() >= 100);
    CHECK_EQ(g.text(), want);
}

TEST(growth_keeps_the_text_after_the_cursor) {
    GapBuffer g(8);
    g.insert("12345678");
    g.move_to(4);
    g.insert("abcd");
    CHECK_EQ(g.text(), std::string("1234abcd5678"));
    CHECK_EQ(g.cursor(), std::size_t(8));
}

TEST(at_reads_single_characters) {
    GapBuffer g;
    g.insert("gap");
    CHECK(g.at(0) == 'g');
    CHECK(g.at(2) == 'p');
    bool thrown = false;
    try {
        g.at(3);
    } catch (const std::out_of_range&) {
        thrown = true;
    }
    CHECK(thrown);
}

TEST(a_long_jump_left_keeps_the_text) {
    GapBuffer g(16);
    g.insert("abcdefghijkl");
    g.move_to(2);
    CHECK_EQ(g.text(), std::string("abcdefghijkl"));
    g.insert("XY");
    CHECK_EQ(g.text(), std::string("abXYcdefghijkl"));
}

TEST(deleting_at_the_end_removes_only_what_is_there) {
    GapBuffer g;
    g.insert("hello");
    g.move_to(3);
    CHECK_EQ(g.erase_after(10), std::size_t(2));
    CHECK_EQ(g.text(), std::string("hel"));
    CHECK_EQ(g.erase_after(1), std::size_t(0));
    CHECK_EQ(g.erase_before(9), std::size_t(3));
    CHECK_EQ(g.size(), std::size_t(0));
}

TEST_MAIN

