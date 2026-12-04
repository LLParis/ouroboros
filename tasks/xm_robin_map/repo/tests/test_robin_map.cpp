#include <stdexcept>
#include <string>
#include <utility>

#include "counted.hpp"
#include "mini_test.hpp"
#include "robin_map.hpp"

static std::string text(int i) { return "map value number " + std::to_string(i) + ", long enough for the heap"; }

using Bucketed = RobinMap<int, int, BucketHash>;

TEST(insert_and_find) {
    RobinMap<std::string, int> m;
    CHECK_EQ(m.capacity(), std::size_t(0));
    CHECK(m.find("missing") == nullptr);
    auto a = m.insert("alpha", 1);
    auto b = m.insert("bravo", 2);
    CHECK(a.second && b.second);
    CHECK_EQ(m.size(), std::size_t(2));
    CHECK_EQ(m.capacity(), std::size_t(8));
    CHECK_EQ(*m.find("alpha"), 1);
    CHECK_EQ(*m.find("bravo"), 2);
    CHECK(m.find("charlie") == nullptr);
}

TEST(insert_keeps_the_first_value) {
    RobinMap<std::string, std::string> m;
    m.insert("key", text(1));
    auto again = m.insert("key", text(2));
    CHECK(!again.second);
    CHECK(*again.first == text(1));
    CHECK_EQ(m.size(), std::size_t(1));
}

TEST(growth_keeps_every_key) {
    RobinMap<int, std::string> m;
    for (int i = 0; i < 200; ++i) m.insert(i * 37, text(i));
    CHECK_EQ(m.size(), std::size_t(200));
    CHECK_EQ(m.capacity(), std::size_t(512));
    for (int i = 0; i < 200; ++i) {
        const std::string* v = m.find(i * 37);
        CHECK(v != nullptr);
        CHECK(*v == text(i));
    }
    CHECK(!m.contains(-1));
}

TEST(growth_happens_at_three_quarters) {
    RobinMap<int, int> m;
    for (int i = 0; i < 6; ++i) m.insert(i, i);
    CHECK_EQ(m.capacity(), std::size_t(8));
    m.insert(6, 6);
    CHECK_EQ(m.capacity(), std::size_t(16));
    for (int i = 7; i < 12; ++i) m.insert(i, i);
    CHECK_EQ(m.capacity(), std::size_t(16));
    m.insert(12, 12);
    CHECK_EQ(m.capacity(), std::size_t(32));
}

TEST(colliding_keys_are_all_found) {
    RobinMap<int, int, BucketHash> m;
    for (int k : {300, 301, 302, 400, 303}) m.insert(k, k * 2);
    for (int k : {300, 301, 302, 400, 303}) {
        CHECK(m.find(k) != nullptr);
        CHECK_EQ(*m.find(k), k * 2);
    }
    CHECK(m.find(304) == nullptr);
    CHECK_EQ(m.distance_at(3), std::size_t(0));
    CHECK_EQ(m.distance_at(4), std::size_t(1));
    CHECK_EQ(m.distance_at(2), Bucketed::npos);
}

TEST(erase_removes_and_destroys) {
    Counted::live = 0;
    {
        RobinMap<int, Counted> m;
        for (int i = 0; i < 20; ++i) m.insert(i, Counted(i));
        CHECK_EQ(Counted::live, 20);
        CHECK(m.erase(7));
        CHECK(!m.erase(7));
        CHECK(m.erase(13));
        CHECK_EQ(Counted::live, 18);
        CHECK_EQ(m.size(), std::size_t(18));
        CHECK(m.find(7) == nullptr);
        CHECK_EQ(m.find(8)->value, 8);
        CHECK_EQ(m.capacity(), std::size_t(32));
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(erase_closes_the_gap_in_a_run) {
    RobinMap<int, int, BucketHash> m;
    for (int k : {200, 201, 202, 203}) m.insert(k, k);
    CHECK(m.erase(201));
    CHECK(m.contains(200) && m.contains(202) && m.contains(203));
    CHECK_EQ(m.distance_at(2), std::size_t(0));
    CHECK_EQ(m.distance_at(3), std::size_t(1));
    CHECK_EQ(m.distance_at(4), std::size_t(2));
    CHECK_EQ(m.distance_at(5), Bucketed::npos);
}

TEST(copies_are_independent) {
    RobinMap<std::string, std::string> a;
    for (int i = 0; i < 10; ++i) a.insert("k" + std::to_string(i), text(i));
    RobinMap<std::string, std::string> b(a);
    *b.find("k3") = "changed";
    CHECK(*a.find("k3") == text(3));
    CHECK_EQ(b.size(), std::size_t(10));
    RobinMap<std::string, std::string> c;
    c = a;
    CHECK(*c.find("k9") == text(9));
}

TEST(reserve_avoids_growth) {
    RobinMap<int, int> m;
    m.reserve(100);
    CHECK_EQ(m.capacity(), std::size_t(256));
    for (int i = 0; i < 100; ++i) m.insert(i, i);
    CHECK_EQ(m.capacity(), std::size_t(256));
    m.reserve(10);
    CHECK_EQ(m.capacity(), std::size_t(256));
}

TEST_MAIN

