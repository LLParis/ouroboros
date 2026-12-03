#include <string>
#include <vector>

#include "config.hpp"
#include "intern.hpp"
#include "mini_test.hpp"

static std::string long_text(int i) { return "a string long enough to need its own buffer " + std::to_string(i); }

TEST(pool_counts_distinct_text) {
    InternPool pool;
    pool.intern("one");
    pool.intern("two");
    pool.intern("one");
    CHECK_EQ(pool.size(), std::size_t(2));
    CHECK(pool.contains("two"));
    CHECK(!pool.contains("three"));
}

TEST(long_strings_stay_put) {
    InternPool pool;
    std::vector<std::string_view> views;
    for (int i = 0; i < 200; ++i) views.push_back(pool.intern(long_text(i)));
    for (int i = 0; i < 200; ++i) CHECK(views[i] == long_text(i));
}

TEST(config_lookup) {
    InternPool pool;
    Config cfg("Name = a value long enough to need its own buffer\n# comment\nmode=fast\n", pool);
    CHECK_EQ(cfg.size(), std::size_t(2));
    CHECK(cfg.get("NAME", "none") == "a value long enough to need its own buffer");
    CHECK(cfg.get("mode", "none") == "fast");
}

TEST(equal_text_gets_the_same_characters) {
    InternPool pool;
    std::string_view first;
    {
        std::string temp = long_text(1);
        first = pool.intern(temp);
    }
    std::string again = long_text(1);
    std::string_view second = pool.intern(again);
    CHECK(second.data() == first.data());
    CHECK_EQ(pool.size(), std::size_t(1));
}

TEST(short_strings_stay_put) {
    InternPool pool;
    std::string_view first = pool.intern("a");
    for (int i = 0; i < 100; ++i) pool.intern(std::to_string(i));
    CHECK(first == "a");
    CHECK(pool.intern("a").data() == first.data());
}

TEST_MAIN

