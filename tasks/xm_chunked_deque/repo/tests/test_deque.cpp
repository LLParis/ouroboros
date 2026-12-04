#include <stdexcept>
#include <string>
#include <utility>

#include "chunked_deque.hpp"
#include "mini_test.hpp"
#include "tracked.hpp"

static std::string word(int i) { return "deque element number " + std::to_string(i) + ", heap sized"; }

TEST(push_back_keeps_order) {
    ChunkedDeque<int> d;
    CHECK(d.empty());
    CHECK_EQ(d.chunk_count(), std::size_t(0));
    for (int i = 0; i < 10; ++i) d.push_back(i * 7);
    CHECK_EQ(d.size(), std::size_t(10));
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    for (int i = 0; i < 10; ++i) CHECK_EQ(d[i], i * 7);
    CHECK_EQ(d.front(), 0);
    CHECK_EQ(d.back(), 63);
}

TEST(push_front_keeps_order) {
    ChunkedDeque<std::string> d;
    for (int i = 0; i < 5; ++i) d.push_front(word(i));
    CHECK_EQ(d.size(), std::size_t(5));
    CHECK_EQ(d.chunk_count(), std::size_t(1));
    for (int i = 0; i < 5; ++i) CHECK(d[i] == word(4 - i));
}

TEST(many_chunks) {
    ChunkedDeque<std::string> d;
    for (int i = 0; i < 100; ++i) d.push_back(word(i));
    CHECK_EQ(d.chunk_count(), std::size_t(13));
    for (int i = 0; i < 100; ++i) CHECK(d[i] == word(i));
}

TEST(used_as_a_queue) {
    ChunkedDeque<std::string> d;
    for (int i = 0; i < 30; ++i) d.push_back(word(i));
    for (int i = 0; i < 20; ++i) {
        CHECK(d.front() == word(i));
        d.pop_front();
    }
    CHECK_EQ(d.size(), std::size_t(10));
    for (int i = 0; i < 10; ++i) CHECK(d[i] == word(20 + i));
    CHECK_EQ(d.chunk_count(), std::size_t(2));
}

TEST(chunks_follow_the_elements) {
    ChunkedDeque<int> d;
    for (int i = 0; i < 8; ++i) d.push_back(i);
    CHECK_EQ(d.chunk_count(), std::size_t(1));
    d.push_back(8);
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    d.pop_back();
    CHECK_EQ(d.chunk_count(), std::size_t(1));
    for (int i = 0; i < 8; ++i) d.pop_back();
    CHECK_EQ(d.chunk_count(), std::size_t(0));
    CHECK(d.empty());
}

TEST(missing_elements_throw) {
    ChunkedDeque<int> d;
    int threw = 0;
    try { d.pop_back(); } catch (const std::out_of_range&) { ++threw; }
    try { d.pop_front(); } catch (const std::out_of_range&) { ++threw; }
    try { d.front(); } catch (const std::out_of_range&) { ++threw; }
    try { d.back(); } catch (const std::out_of_range&) { ++threw; }
    d.push_back(1);
    try { d.at(1); } catch (const std::out_of_range&) { ++threw; }
    try { d.erase(1); } catch (const std::out_of_range&) { ++threw; }
    CHECK_EQ(threw, 6);
    CHECK_EQ(d.at(0), 1);
}

TEST(copies_are_independent) {
    ChunkedDeque<std::string> a;
    for (int i = 0; i < 12; ++i) a.push_back(word(i));
    ChunkedDeque<std::string> b(a);
    b[3] = "changed";
    CHECK(a[3] == word(3));
    CHECK_EQ(b.size(), std::size_t(12));
    CHECK_EQ(b.chunk_count(), std::size_t(2));
    ChunkedDeque<std::string> c;
    c = a;
    CHECK(c[11] == word(11));
}

TEST(erase_closes_the_gap) {
    ChunkedDeque<std::string> d;
    for (int i = 0; i < 12; ++i) d.push_back(word(i));
    d.erase(9);
    d.erase(2);
    CHECK_EQ(d.size(), std::size_t(10));
    const int want[] = {0, 1, 3, 4, 5, 6, 7, 8, 10, 11};
    for (int i = 0; i < 10; ++i) CHECK(d[i] == word(want[i]));
}

TEST(elements_are_destroyed_once) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> d;
        for (int i = 0; i < 20; ++i) d.push_back(Tracked(i));
        CHECK_EQ(Tracked::live, 20);
        for (int i = 0; i < 5; ++i) d.pop_back();
        CHECK_EQ(Tracked::live, 15);
        Tracked* third = &d[3];
        for (int i = 0; i < 4; ++i) d.push_back(Tracked(100 + i));
        CHECK(&d[3] == third);
        CHECK_EQ(third->value, 3);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST_MAIN

