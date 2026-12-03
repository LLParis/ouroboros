#include "lru.hpp"
#include "mini_test.hpp"

TEST(put_then_get) {
    LruCache c(2);
    c.put(1, 10);
    int v = 0;
    CHECK(c.get(1, v));
    CHECK_EQ(v, 10);
}

TEST(evicts_oldest) {
    LruCache c(2);
    c.put(1, 10);
    c.put(2, 20);
    c.put(3, 30);
    int v = 0;
    CHECK(!c.get(1, v));
    CHECK(c.get(3, v));
    CHECK_EQ(c.size(), std::size_t(2));
}

TEST(get_counts_as_use) {
    LruCache c(2);
    c.put(1, 10);
    c.put(2, 20);
    int v = 0;
    CHECK(c.get(1, v));
    c.put(3, 30);
    CHECK(c.get(1, v));
    CHECK(!c.get(2, v));
}

TEST(overwrite_then_read) {
    LruCache c(2);
    c.put(1, 10);
    c.put(1, 11);
    int v = 0;
    CHECK(c.get(1, v));
    CHECK_EQ(v, 11);
}

TEST_MAIN
