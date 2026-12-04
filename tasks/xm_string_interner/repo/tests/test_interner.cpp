#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "interner.hpp"
#include "mini_test.hpp"

using Id = Interner::Id;

TEST(equal_strings_share_an_id) {
    Interner in;
    const Id a = in.intern("alpha");
    const Id b = in.intern("beta");
    CHECK(a != b);
    CHECK_EQ(in.intern("alpha"), a);
    CHECK_EQ(in.intern("beta"), b);
    CHECK_EQ(in.size(), std::size_t(2));
}

TEST(ids_are_dense_in_first_seen_order) {
    Interner in;
    CHECK_EQ(in.intern("x"), Id(0));
    CHECK_EQ(in.intern("y"), Id(1));
    CHECK_EQ(in.intern("x"), Id(0));
    CHECK_EQ(in.intern("z"), Id(2));
}

TEST(view_returns_the_stored_text) {
    Interner in;
    const Id a = in.intern("hello");
    const Id b = in.intern("world");
    CHECK(in.view(a) == "hello");
    CHECK(in.view(b) == "world");
    CHECK(in.view(a).data() != in.view(b).data());
}

TEST(find_does_not_add) {
    Interner in;
    in.intern("present");
    CHECK(in.find("present").has_value());
    CHECK_EQ(*in.find("present"), Id(0));
    CHECK(!in.find("absent").has_value());
    CHECK_EQ(in.size(), std::size_t(1));
}

TEST(the_empty_string_is_a_string) {
    Interner in;
    const Id e = in.intern("");
    const Id a = in.intern("a");
    CHECK(e != a);
    CHECK_EQ(in.intern(""), e);
    CHECK_EQ(in.view(e).size(), std::size_t(0));
    CHECK_EQ(in.c_str(e)[0], '\0');
}

TEST(c_str_is_terminated) {
    Interner in;
    in.intern("first");
    const Id id = in.intern("second");
    CHECK_EQ(std::strlen(in.c_str(id)), std::size_t(6));
    CHECK_EQ(std::string(in.c_str(id)), std::string("second"));
}

TEST(clear_empties_the_interner) {
    Interner in;
    in.intern("one");
    in.intern("two");
    in.clear();
    CHECK_EQ(in.size(), std::size_t(0));
    CHECK_EQ(in.bytes(), std::size_t(0));
    CHECK_EQ(in.intern("three"), Id(0));
    CHECK(in.view(0) == "three");
}

TEST(early_views_survive_many_more_names) {
    Interner in;
    std::vector<std::string_view> kept;
    for (int i = 0; i < 400; ++i) {
        const Id id = in.intern("identifier_number_" + std::to_string(i));
        kept.push_back(in.view(id));
    }
    for (int i = 0; i < 400; ++i) CHECK(kept[i] == "identifier_number_" + std::to_string(i));
    CHECK_EQ(in.size(), std::size_t(400));
}

TEST(bytes_counts_the_stored_text) {
    Interner in;
    in.intern("abc");
    in.intern("de");
    CHECK_EQ(in.bytes(), std::size_t(5));
    for (int i = 0; i < 100; ++i) in.intern("name" + std::to_string(i));
    CHECK_EQ(*in.find("name7"), Id(9));
    CHECK(in.view(*in.find("name42")) == "name42");
}

TEST_MAIN

