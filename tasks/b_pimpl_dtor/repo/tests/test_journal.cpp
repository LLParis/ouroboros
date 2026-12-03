#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

#include "journal.hpp"
#include "mini_test.hpp"

static Journal make_trip_log() {
    Journal j("trip");
    j.append("left at dawn");
    j.append("reached the pass");
    return j;
}

TEST(append_and_read) {
    Journal j("lab");
    CHECK(j.title() == "lab");
    CHECK_EQ(j.line_count(), std::size_t(0));
    j.append("mixed");
    j.append("heated");
    CHECK_EQ(j.line_count(), std::size_t(2));
    CHECK(j.line(1) == "heated");
}

TEST(text_joins_lines) {
    Journal j("lab");
    CHECK(j.text() == "");
    j.append("one");
    j.append("two");
    CHECK(j.text() == "one\ntwo\n");
}

TEST(line_checks_range) {
    Journal j("lab");
    j.append("only");
    bool threw = false;
    try {
        j.line(1);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(returned_by_value) {
    const Journal j = make_trip_log();
    CHECK(j.title() == "trip");
    CHECK_EQ(j.line_count(), std::size_t(2));
}

TEST(move_carries_lines) {
    Journal a("moved");
    a.append("first");
    Journal b(std::move(a));
    CHECK(b.title() == "moved");
    CHECK(b.line(0) == "first");
    Journal c("other");
    c = std::move(b);
    CHECK(c.title() == "moved");
    CHECK_EQ(c.line_count(), std::size_t(1));
}

TEST(copy_has_same_content) {
    Journal a("orig");
    a.append("x");
    a.append("y");
    const Journal b(a);
    CHECK(b.title() == "orig");
    CHECK(b.text() == a.text());
    Journal c("other");
    c = a;
    CHECK(c.title() == "orig");
    CHECK(c.line(1) == "y");
}

TEST_MAIN
