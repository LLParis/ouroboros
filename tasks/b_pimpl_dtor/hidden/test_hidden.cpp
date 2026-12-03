#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "journal.hpp"
#include "mini_test.hpp"

static Journal filled(const std::string& title, int lines) {
    Journal j(title);
    for (int i = 0; i < lines; ++i) j.append(title + std::to_string(i));
    return j;
}

TEST(copy_is_independent) {
    Journal a = filled("a", 2);
    Journal b(a);
    b.append("only in b");
    CHECK_EQ(a.line_count(), std::size_t(2));
    CHECK_EQ(b.line_count(), std::size_t(3));
    a.append("only in a");
    a.append("again");
    CHECK(b.line(2) == "only in b");
    CHECK_EQ(a.line_count(), std::size_t(4));
    CHECK(b.title() == "a");
}

TEST(copy_assignment_replaces_and_is_independent) {
    Journal a = filled("a", 3);
    Journal b = filled("b", 1);
    b = a;
    CHECK(b.title() == "a");
    CHECK(b.text() == "a0\na1\na2\n");
    b.append("more");
    CHECK_EQ(a.line_count(), std::size_t(3));
    a = filled("z", 0);
    CHECK_EQ(b.line_count(), std::size_t(4));
    CHECK(b.title() == "a");
}

TEST(self_assignment_changes_nothing) {
    Journal a = filled("self", 2);
    const Journal& same = a;
    a = same;
    CHECK(a.title() == "self");
    CHECK(a.text() == "self0\nself1\n");
}

TEST(moved_from_is_empty_and_usable) {
    Journal a = filled("src", 2);
    Journal b(std::move(a));
    CHECK(a.title() == "");
    CHECK_EQ(a.line_count(), std::size_t(0));
    CHECK(a.text() == "");
    bool threw = false;
    try {
        a.line(0);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    a.append("fresh");
    CHECK_EQ(a.line_count(), std::size_t(1));
    CHECK(a.line(0) == "fresh");
    CHECK(b.text() == "src0\nsrc1\n");
}

TEST(move_assignment_transfers) {
    Journal a = filled("src", 2);
    Journal b = filled("dst", 5);
    b = std::move(a);
    CHECK(b.title() == "src");
    CHECK_EQ(b.line_count(), std::size_t(2));
    CHECK(a.title() == "");
    CHECK_EQ(a.line_count(), std::size_t(0));
    a.append("after");
    CHECK(a.text() == "after\n");
    CHECK(b.text() == "src0\nsrc1\n");
}

TEST(copy_of_moved_from_is_empty) {
    Journal a = filled("src", 2);
    Journal sink(std::move(a));
    Journal copy(a);
    CHECK(copy.title() == "");
    CHECK_EQ(copy.line_count(), std::size_t(0));
    Journal full = filled("full", 3);
    full = a;
    CHECK_EQ(full.line_count(), std::size_t(0));
    CHECK(full.title() == "");
    full.append("x");
    CHECK_EQ(a.line_count(), std::size_t(0));
    CHECK_EQ(sink.line_count(), std::size_t(2));
}

TEST(assigning_to_a_moved_from_journal) {
    Journal a = filled("src", 1);
    Journal sink(std::move(a));
    const Journal other = filled("other", 2);
    a = other;
    CHECK(a.title() == "other");
    CHECK(a.text() == "other0\nother1\n");
    Journal b = filled("b", 1);
    Journal sink2(std::move(b));
    b = filled("third", 3);
    CHECK(b.title() == "third");
    CHECK_EQ(b.line_count(), std::size_t(3));
}

TEST(moves_are_noexcept) {
    static_assert(std::is_nothrow_move_constructible_v<Journal>);
    static_assert(std::is_nothrow_move_assignable_v<Journal>);
    static_assert(std::is_copy_constructible_v<Journal>);
    static_assert(std::is_copy_assignable_v<Journal>);
    std::vector<Journal> shelf;
    for (int i = 0; i < 40; ++i) shelf.push_back(filled("j" + std::to_string(i), i % 4));
    for (int i = 0; i < 40; ++i) {
        CHECK(shelf[i].title() == "j" + std::to_string(i));
        CHECK_EQ(shelf[i].line_count(), std::size_t(i % 4));
    }
}

TEST_MAIN
