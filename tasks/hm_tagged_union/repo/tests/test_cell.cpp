#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

#include "cell.hpp"
#include "counted.hpp"
#include "mini_test.hpp"

using Kind = Cell::Kind;

static const std::string kLong = "a text value that is far too long for the small string buffer";

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

TEST(a_default_cell_is_empty) {
    Cell c;
    CHECK(c.kind() == Kind::Empty);
    CHECK(!c.valueless());
    CHECK(throws<std::logic_error>([&] { c.as_int(); }));
    CHECK(throws<std::logic_error>([&] { c.as_text(); }));
    CHECK(c == Cell());
}

TEST(each_alternative_can_be_held) {
    {
        Cell i(std::int64_t(-42));
        Cell t(kLong);
        Cell b(Counted(5));
        CHECK(i.kind() == Kind::Int);
        CHECK_EQ(i.as_int(), std::int64_t(-42));
        CHECK(t.kind() == Kind::Text);
        CHECK_EQ(t.as_text(), kLong);
        CHECK(b.kind() == Kind::Blob);
        CHECK_EQ(b.as_blob().value, 5);
        CHECK_EQ(Counted::live, 1);
        CHECK(throws<std::logic_error>([&] { b.as_text(); }));
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(emplace_switches_alternatives) {
    {
        Cell c;
        c.emplace_text(kLong);
        CHECK_EQ(c.as_text(), kLong);
        c.emplace_int(7);
        CHECK_EQ(c.as_int(), std::int64_t(7));
        c.emplace_blob(Counted(3));
        CHECK_EQ(Counted::live, 1);
        c.emplace_text("short");
        CHECK(c.kind() == Kind::Text);
        CHECK_EQ(Counted::live, 0);
        c.emplace_blob(Counted(4)).value = 40;
        CHECK_EQ(c.as_blob().value, 40);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(moving_a_cell_carries_the_value) {
    Cell a(kLong);
    Cell b(std::move(a));
    CHECK(b.kind() == Kind::Text);
    CHECK_EQ(b.as_text(), kLong);
    Cell c(std::int64_t(9));
    c = std::move(b);
    CHECK_EQ(c.as_text(), kLong);
}

TEST(reset_releases_the_value) {
    Cell c(Counted(8));
    CHECK_EQ(Counted::live, 1);
    c.reset();
    CHECK(c.kind() == Kind::Empty);
    CHECK_EQ(Counted::live, 0);
    c.reset();
    CHECK(c.kind() == Kind::Empty);
}

TEST(equality_compares_kind_and_value) {
    CHECK(Cell(std::int64_t(1)) == Cell(std::int64_t(1)));
    CHECK(!(Cell(std::int64_t(1)) == Cell(std::int64_t(2))));
    CHECK(!(Cell(std::int64_t(1)) == Cell(std::string("1"))));
    CHECK(Cell(kLong) == Cell(kLong));
    CHECK(Cell(Counted(3)) == Cell(Counted(3)));
    CHECK(!(Cell() == Cell(std::int64_t(0))));
}

TEST(copies_are_independent) {
    Cell a(kLong);
    {
        Cell b(a);
        CHECK(b == a);
        b.as_text() += "!";
        CHECK_EQ(a.as_text(), kLong);
    }
    CHECK_EQ(a.as_text(), kLong);
}

TEST(copy_assignment_between_alternatives) {
    {
        Cell text(kLong);
        Cell num(std::int64_t(5));
        Cell blob(Counted(6));
        num = text;
        CHECK_EQ(num.as_text(), kLong);
        text = blob;
        CHECK_EQ(text.as_blob().value, 6);
        CHECK_EQ(Counted::live, 2);
        blob = Cell(std::int64_t(11));
        CHECK_EQ(blob.as_int(), std::int64_t(11));
        CHECK_EQ(Counted::live, 1);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(swap_exchanges_values) {
    Cell a(kLong);
    Cell b(std::int64_t(3));
    a.swap(b);
    CHECK_EQ(a.as_int(), std::int64_t(3));
    CHECK_EQ(b.as_text(), kLong);
}

TEST_MAIN

