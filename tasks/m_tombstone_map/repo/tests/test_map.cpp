#include <string>

#include "mini_test.hpp"
#include "strmap.hpp"

TEST(put_get_overwrite) {
    StrMap m;
    m.put("a", 1);
    m.put("b", 2);
    m.put("a", 3);
    int v = 0;
    CHECK(m.get("a", v));
    CHECK_EQ(v, 3);
    CHECK(!m.get("zz", v));
    CHECK_EQ(m.size(), std::size_t(2));
}

TEST(grow_keeps_every_entry) {
    StrMap m;
    for (int i = 0; i < 500; ++i) m.put("k" + std::to_string(i), i);
    CHECK_EQ(m.size(), std::size_t(500));
    int v = 0;
    for (int i = 0; i < 500; ++i) {
        CHECK(m.get("k" + std::to_string(i), v));
        CHECK_EQ(v, i);
    }
}

// "Aa" and "BB" hash alike, so these two share a probe chain.
TEST(lookup_after_erasing_a_neighbor) {
    StrMap m;
    m.put("Aa", 1);
    m.put("BB", 2);
    CHECK(m.erase("Aa"));
    CHECK(!m.erase("Aa"));
    int v = 0;
    CHECK(m.get("BB", v));
    CHECK_EQ(v, 2);
}

TEST(steady_churn_keeps_working) {
    StrMap m;
    int v = 0;
    for (int i = 0; i < 2000; ++i) {
        std::string key = "k" + std::to_string(i);
        m.put(key, i);
        CHECK(m.get(key, v));
        CHECK(m.erase(key));
        CHECK(!m.get(key, v));
    }
    CHECK_EQ(m.size(), std::size_t(0));
}

TEST(long_keys) {
    StrMap m;
    std::string prefix(60, 'x');
    for (int i = 0; i < 50; ++i) m.put(prefix + std::to_string(i), i);
    int v = 0;
    CHECK(m.get(prefix + "49", v));
    CHECK_EQ(v, 49);
}

TEST_MAIN

