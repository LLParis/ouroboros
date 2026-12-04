#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "format.hpp"
#include "mini_test.hpp"
#include "tally.hpp"

TEST(counts_add_up) {
    tally::Counter c;
    CHECK(c.add_line("apple,3"));
    CHECK(c.add_line("pear,1"));
    CHECK(c.add_line("apple,-1"));
    CHECK_EQ(c.total("apple"), 2L);
    CHECK_EQ(c.total("pear"), 1L);
    CHECK_EQ(c.total("plum"), 0L);
    CHECK_EQ(c.size(), std::size_t(2));
}

TEST(bad_lines_are_refused) {
    tally::Counter c;
    CHECK(!c.add_line("apple"));
    CHECK(!c.add_line(",3"));
    CHECK(!c.add_line("apple,"));
    CHECK(!c.add_line("apple,3x"));
    CHECK(!c.add_line("apple;3"));
    CHECK_EQ(c.size(), std::size_t(0));
}

TEST(rows_are_sorted) {
    tally::Counter c;
    c.add_line("pear,1");
    c.add_line("apple,2");
    c.add_line("fig,3");
    const std::vector<std::pair<std::string, long>> expected = {{"apple", 2}, {"fig", 3}, {"pear", 1}};
    CHECK(c.rows() == expected);
}

TEST(rows_are_formatted) {
    CHECK(tally::format_row("ab", 5) == "ab" + std::string(7, ' ') + "5");
    CHECK(tally::format_row("abcdefghij", 12) == "abcdefghij 12");
}

TEST_MAIN
