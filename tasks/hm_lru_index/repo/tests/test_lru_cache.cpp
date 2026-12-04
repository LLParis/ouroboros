#include <string>
#include <vector>

#include "counted.hpp"
#include "lru_cache.hpp"
#include "mini_test.hpp"

using Keys = std::vector<std::string>;
using Cache = LruCache<std::string, int>;

TEST(put_and_get) {
    Cache c(3);
    CHECK_EQ(c.capacity(), std::size_t(3));
    int* p = c.put("one", 1);
    CHECK(p != nullptr && *p == 1);
    c.put("two", 2);
    CHECK_EQ(*c.get("one"), 1);
    CHECK(c.get("three") == nullptr);
    CHECK_EQ(c.size(), std::size_t(2));
    CHECK(c.contains("two"));
    CHECK(!c.contains("three"));
}

TEST(the_least_recent_entry_is_evicted) {
    Cache c(2);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK(!c.contains("a"));
    CHECK(c.keys() == (Keys{"c", "b"}));
    CHECK_EQ(c.evictions(), std::size_t(1));
    CHECK_EQ(c.size(), std::size_t(2));
}

TEST(get_refreshes_recency) {
    Cache c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK_EQ(*c.get("a"), 1);
    CHECK(c.keys() == (Keys{"a", "c", "b"}));
    c.put("d", 4);
    CHECK(c.keys() == (Keys{"d", "a", "c"}));
    CHECK(c.get("b") == nullptr);
}

TEST(overwrite_refreshes_recency) {
    Cache c(4);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    int* p = c.put("a", 10);
    CHECK(p != nullptr && *p == 10);
    CHECK(c.keys() == (Keys{"a", "c", "b"}));
    CHECK_EQ(*c.peek("a"), 10);
    CHECK_EQ(c.size(), std::size_t(3));
    c.put("d", 4);
    c.put("e", 5);
    CHECK(c.keys() == (Keys{"e", "d", "a", "c"}));
}

TEST(peek_does_not_refresh) {
    Cache c(2);
    c.put("a", 1);
    c.put("b", 2);
    CHECK_EQ(*c.peek("a"), 1);
    c.put("c", 3);
    CHECK(c.keys() == (Keys{"c", "b"}));
    CHECK(c.peek("a") == nullptr);
}

TEST(erase_removes_an_entry) {
    Cache c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK(c.erase("b"));
    CHECK(!c.erase("b"));
    CHECK_EQ(c.size(), std::size_t(2));
    CHECK(c.get("b") == nullptr);
    c.put("d", 4);
    c.put("e", 5);
    CHECK(c.keys() == (Keys{"e", "d", "c"}));
}

TEST(pop_oldest_returns_the_least_recent_entry) {
    Cache c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    c.get("a");
    auto popped = c.pop_oldest();
    CHECK(popped.has_value());
    CHECK_EQ(popped->first, std::string("b"));
    CHECK_EQ(popped->second, 2);
    CHECK(c.keys() == (Keys{"a", "c"}));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.evictions(), std::size_t(0));
}

TEST(clear_empties_the_cache) {
    Cache c(2);
    c.put("a", 1);
    c.put("b", 2);
    c.clear();
    CHECK_EQ(c.size(), std::size_t(0));
    CHECK(c.get("a") == nullptr);
    c.put("c", 3);
    CHECK(c.keys() == (Keys{"c"}));
}

TEST(values_are_released) {
    {
        LruCache<int, Counted> c(2);
        c.put(1, Counted(1));
        c.put(2, Counted(2));
        c.put(3, Counted(3));
        CHECK_EQ(Counted::live, 2);
        c.erase(2);
        CHECK_EQ(Counted::live, 1);
        CHECK_EQ(c.peek(3)->value, 3);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST_MAIN

