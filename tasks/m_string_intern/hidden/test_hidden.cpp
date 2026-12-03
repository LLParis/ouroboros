#include <memory>
#include <random>
#include <string>
#include <vector>

#include "config.hpp"
#include "intern.hpp"
#include "mini_test.hpp"

static std::string long_text(int i) { return "a string long enough to need its own buffer " + std::to_string(i); }

TEST(views_never_move_under_heavy_load) {
    InternPool pool;
    std::vector<std::string_view> views;
    std::vector<std::string> expect;
    std::mt19937 gen(7);
    for (int i = 0; i < 60000; ++i) {
        std::string s = gen() % 2 ? std::to_string(i) : long_text(i);
        views.push_back(pool.intern(s));
        expect.push_back(s);
    }
    for (std::size_t i = 0; i < views.size(); i += 1) CHECK(views[i] == expect[i]);
    for (std::size_t i = 0; i < views.size(); i += 97) CHECK(pool.intern(expect[i]).data() == views[i].data());
}

TEST(text_may_be_a_view_into_the_pool) {
    InternPool pool;
    std::string_view whole = pool.intern("hello world");
    std::string_view part = pool.intern(whole.substr(6));
    CHECK(part == "world");
    CHECK(part.data() != whole.data() + 6);
    for (int i = 0; i < 100; ++i) pool.intern(pool.intern(std::to_string(i)).substr(0, 1));
    CHECK(whole == "hello world");
}

TEST(copy_outlives_the_original) {
    auto original = std::make_unique<InternPool>();
    std::string_view old_view = original->intern("x");
    original->intern(long_text(5));
    InternPool copy(*original);
    CHECK_EQ(copy.size(), std::size_t(2));
    CHECK(copy.intern("x").data() != old_view.data());
    original.reset();
    CHECK(copy.contains(long_text(5)));
    CHECK(copy.intern(long_text(5)) == long_text(5));
    CHECK(copy.intern("x") == "x");
    CHECK_EQ(copy.size(), std::size_t(2));
}

TEST(assignment_outlives_the_original) {
    InternPool target;
    target.intern("gone");
    {
        InternPool source;
        source.intern("y");
        source.intern(long_text(6));
        target = source;
        target = *&target;
    }
    CHECK(!target.contains("gone"));
    CHECK_EQ(target.size(), std::size_t(2));
    CHECK(target.intern("y") == "y");
    CHECK(target.intern(long_text(6)) == long_text(6));
}

TEST(moved_pool_keeps_views_valid) {
    auto source = std::make_unique<InternPool>();
    std::string_view a = source->intern("s");
    std::string_view b = source->intern(long_text(7));
    InternPool dest(std::move(*source));
    source.reset();
    CHECK(a == "s");
    CHECK(b == long_text(7));
    CHECK(dest.intern("s").data() == a.data());
    InternPool second;
    second.intern("old");
    second = std::move(dest);
    CHECK(a == "s");
    CHECK(second.intern(long_text(7)).data() == b.data());
}

TEST(config_parsing_rules) {
    InternPool pool;
    Config cfg("  A b = 1 \n\n#x=2\nno equals here\n  # y = 3\nA B=two words \nempty=\n=novalue\nC = d = e", pool);
    CHECK(cfg.get("a b", "?") == "two words");
    CHECK(cfg.get("EMPTY", "?") == "");
    CHECK(cfg.get("", "?") == "novalue");
    CHECK(cfg.get("c", "?") == "d = e");
    CHECK_EQ(cfg.size(), std::size_t(4));
    CHECK(pool.contains("a b"));
    CHECK(!pool.contains("A b"));
}

TEST(config_views_and_fallback) {
    InternPool pool;
    std::string text = "k = " + long_text(8) + "\ns = v\n";
    Config cfg(text, pool);
    text.assign(text.size(), '#');
    std::string fallback = long_text(9);
    std::string_view missing = cfg.get("absent", fallback);
    CHECK(missing.data() == fallback.data());
    std::string_view hit = cfg.get("K", fallback);
    std::string_view small = cfg.get("S", fallback);
    CHECK(cfg.get("k", fallback).data() == hit.data());
    CHECK(hit == long_text(8));
    CHECK(small == "v");
}

TEST_MAIN
