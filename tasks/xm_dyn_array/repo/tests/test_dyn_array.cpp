#include <stdexcept>
#include <string>

#include "dyn_array.hpp"
#include "mini_test.hpp"
#include "tracked.hpp"

TEST(push_back_stores_values_in_order) {
    DynArray<int> a;
    CHECK(a.empty());
    CHECK_EQ(a.capacity(), std::size_t(0));
    for (int i = 0; i < 10; ++i) a.push_back(i * 3);
    CHECK_EQ(a.size(), std::size_t(10));
    for (int i = 0; i < 10; ++i) CHECK_EQ(a[i], i * 3);
}

TEST(capacity_follows_the_growth_rule) {
    DynArray<int> a;
    a.push_back(1);
    CHECK_EQ(a.capacity(), std::size_t(4));
    for (int i = 0; i < 4; ++i) a.push_back(i);
    CHECK_EQ(a.capacity(), std::size_t(8));
    for (int i = 0; i < 4; ++i) a.push_back(i);
    CHECK_EQ(a.capacity(), std::size_t(16));
}

TEST(reserve_is_exact_and_never_shrinks) {
    DynArray<std::string> a;
    a.reserve(7);
    CHECK_EQ(a.capacity(), std::size_t(7));
    a.reserve(3);
    CHECK_EQ(a.capacity(), std::size_t(7));
    for (int i = 0; i < 8; ++i) a.push_back("string number " + std::to_string(i));
    CHECK_EQ(a.capacity(), std::size_t(14));
    CHECK(a[7] == "string number 7");
}

TEST(erase_removes_a_range) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a;
        for (int i = 0; i < 8; ++i) a.push_back(Tracked(i));
        CHECK_EQ(a.erase(2, 5), std::size_t(2));
        CHECK_EQ(a.size(), std::size_t(5));
        int want[] = {0, 1, 5, 6, 7};
        for (int i = 0; i < 5; ++i) CHECK_EQ(a[i].value, want[i]);
        CHECK_EQ(Tracked::live, 5);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(insert_in_the_middle) {
    DynArray<std::string> a;
    for (int i = 0; i < 4; ++i) a.push_back("s" + std::to_string(i));
    a.insert(1, "new");
    a.insert(0, "front");
    CHECK_EQ(a.size(), std::size_t(6));
    const char* want[] = {"front", "s0", "new", "s1", "s2", "s3"};
    for (int i = 0; i < 6; ++i) CHECK(a[i] == want[i]);
}

TEST(index_errors_throw) {
    DynArray<int> a;
    bool threw = false;
    try { a.pop_back(); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    a.push_back(5);
    threw = false;
    try { a.at(1); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(a.at(0), 5);
    threw = false;
    try { a.insert(2, 9); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(a.size(), std::size_t(1));
}

TEST(copies_are_independent) {
    DynArray<std::string> a;
    for (int i = 0; i < 5; ++i) a.push_back("copy me " + std::to_string(i));
    DynArray<std::string> b(a);
    CHECK_EQ(b.capacity(), std::size_t(5));
    b[0] = "changed";
    CHECK(a[0] == "copy me 0");
    DynArray<std::string> c;
    c = a;
    CHECK_EQ(c.size(), std::size_t(5));
    c[1] = "changed";
    CHECK(a[1] == "copy me 1");
    CHECK(c[4] == "copy me 4");
}

TEST(resize_and_clear) {
    Tracked::reset_counters();
    {
        DynArray<Tracked> a;
        a.resize(6);
        CHECK_EQ(a.size(), std::size_t(6));
        CHECK_EQ(a.capacity(), std::size_t(6));
        CHECK_EQ(Tracked::live, 6);
        a.resize(2);
        CHECK_EQ(Tracked::live, 2);
        CHECK_EQ(a.capacity(), std::size_t(6));
        a.clear();
        CHECK_EQ(Tracked::live, 0);
        CHECK_EQ(a.capacity(), std::size_t(6));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(a_moved_array_takes_the_storage) {
    DynArray<std::string> a;
    for (int i = 0; i < 5; ++i) a.push_back("move me " + std::to_string(i));
    const std::string* where = a.data();
    DynArray<std::string> b(std::move(a));
    CHECK(b.data() == where);
    CHECK_EQ(b.size(), std::size_t(5));
    CHECK(b[3] == "move me 3");
    DynArray<std::string> c;
    c = std::move(b);
    CHECK(c.data() == where);
    CHECK(c[4] == "move me 4");
}

TEST_MAIN

