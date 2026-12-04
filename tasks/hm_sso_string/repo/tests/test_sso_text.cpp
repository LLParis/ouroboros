#include <string>
#include <string_view>

#include "line_table.hpp"
#include "mini_test.hpp"
#include "sso_text.hpp"

static const std::string kLong = "a line that is clearly longer than fifteen bytes";

TEST(short_text_stays_inline) {
    SsoText a("hello");
    CHECK(a.is_inline());
    CHECK_EQ(a.capacity(), std::size_t(15));
    CHECK_EQ(a.size(), std::size_t(5));
    CHECK_EQ(std::string(a.c_str()), std::string("hello"));
    SsoText b;
    CHECK(b.empty());
    CHECK(b.is_inline());
}

TEST(long_text_gets_an_exact_heap_block) {
    SsoText a(kLong);
    CHECK(!a.is_inline());
    CHECK_EQ(a.capacity(), kLong.size());
    CHECK_EQ(a.view(), std::string_view(kLong));
    SsoText b(a);
    b.append("!");
    CHECK_EQ(a.view(), std::string_view(kLong));
}

TEST(append_grows_by_the_rule) {
    SsoText a("0123456789");
    a.append("abcdefghij");
    CHECK_EQ(a.size(), std::size_t(20));
    CHECK_EQ(a.capacity(), std::size_t(30));
    a.append("ABCDEFGHIJKLMNOPQRST");
    CHECK_EQ(a.capacity(), std::size_t(60));
    a.append(std::string(100, 'z'));
    CHECK_EQ(a.capacity(), std::size_t(140));
    CHECK_EQ(a.view().substr(0, 22), std::string_view("0123456789abcdefghijAB"));
}

TEST(insert_and_erase_edit_in_place) {
    SsoText a("hello world, hello moon");
    a.insert(6, "big ");
    CHECK_EQ(a.view(), std::string_view("hello big world, hello moon"));
    a.erase(0, 6);
    CHECK_EQ(a.view(), std::string_view("big world, hello moon"));
    a.erase(9);
    CHECK_EQ(a.view(), std::string_view("big world"));
}

TEST(texts_compare_by_content) {
    SsoText a("apple"), b("apple"), c("apricot");
    CHECK(a == b);
    CHECK(!(a == c));
    CHECK_EQ(a.compare("apple pie"), -1);
    CHECK_EQ(c.compare("apple"), 1);
    CHECK_EQ(a.compare("apple"), 0);
}

TEST(a_table_of_short_lines_splits_and_joins) {
    LineTable t("alpha\nbeta\ngamma");
    CHECK_EQ(t.line_count(), std::size_t(3));
    CHECK_EQ(t.line(1), std::string_view("beta"));
    t.join(0);
    CHECK_EQ(t.text(), std::string("alphabeta\ngamma"));
    t.split(0, 5);
    CHECK_EQ(t.text(), std::string("alpha\nbeta\ngamma"));
    t.remove(1);
    t.swap_lines(0, 1);
    t.indent(1, 2);
    CHECK_EQ(t.line(1), std::string_view("  alpha"));
    CHECK_EQ(t.total_bytes(), std::size_t(13));
    std::size_t line = 9, col = 9;
    CHECK(t.find("pha", line, col));
    CHECK_EQ(line, std::size_t(1));
    CHECK_EQ(col, std::size_t(4));
    CHECK(!t.find("beta", line, col));
    t.swap_lines(0, 1);
    t.remove(0);
    t.split(0, 0);
    t.append_to(0, "alpha");
    CHECK_EQ(t.text(), std::string("alpha\ngamma"));
}

TEST(a_table_of_long_lines_can_grow) {
    LineTable t(kLong + "\n" + kLong + " two");
    CHECK_EQ(t.line_count(), std::size_t(2));
    t.duplicate(0);
    CHECK_EQ(t.line_count(), std::size_t(3));
    CHECK_EQ(t.line(1), std::string_view(kLong));
    CHECK_EQ(std::string(t.line(2)), kLong + " two");
}

TEST(splitting_a_line_in_a_table_of_four) {
    LineTable t(kLong + " 0\n" + kLong + " 1\n" + kLong + " 2\n" + kLong + " 3");
    t.split(1, 6);
    CHECK_EQ(t.line_count(), std::size_t(5));
    CHECK_EQ(t.line(1), std::string_view("a line"));
    CHECK_EQ(std::string(t.line(2)), (kLong + " 1").substr(6));
    CHECK_EQ(std::string(t.line(4)), kLong + " 3");
}

TEST(a_line_can_be_appended_to_itself) {
    LineTable t(kLong);
    t.append_to(0, t.line(0));
    CHECK_EQ(std::string(t.line(0)), kLong + kLong);
}

TEST_MAIN

