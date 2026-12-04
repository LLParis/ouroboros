#include <algorithm>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "counted.hpp"
#include "lru_cache.hpp"
#include "mini_test.hpp"

using Keys = std::vector<std::string>;
using Cache = LruCache<std::string, int>;
using TextCache = LruCache<std::string, std::string>;

static std::string big(char c) { return std::string(48, c); }

TEST(pointers_stay_put_while_the_cache_is_used) {
    TextCache c(4);
    std::string* a = c.put("a", big('a'));
    c.put("b", "bee");
    c.put("c", "sea");
    CHECK(c.get("a") == a);
    c.get("b");
    c.get("c");
    c.put("d", "dee");
    c.get("a");
    c.get("d");
    CHECK_EQ(*a, big('a'));
    a->append("!");
    CHECK_EQ(c.peek("a")->size(), std::size_t(49));
    std::string* again = c.put("a", "short");
    CHECK(again == a);
    CHECK_EQ(*a, std::string("short"));
    CHECK(c.keys() == (Keys{"a", "d", "c", "b"}));
}

TEST(overwriting_in_a_full_cache_never_evicts) {
    Cache c(3);
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    c.put("a", 10);
    CHECK(c.contains("a") && c.contains("b") && c.contains("c"));
    CHECK_EQ(c.evictions(), std::size_t(0));
    CHECK(c.keys() == (Keys{"a", "c", "b"}));
    c.put("b", 20);
    CHECK(c.keys() == (Keys{"b", "a", "c"}));
    c.put("d", 4);
    CHECK(c.keys() == (Keys{"d", "b", "a"}));
    CHECK_EQ(c.evictions(), std::size_t(1));
    CHECK_EQ(*c.peek("b"), 20);
    CHECK_EQ(*c.peek("a"), 10);
}

TEST(a_cache_of_capacity_zero_holds_nothing) {
    {
        LruCache<std::string, Counted> c(0);
        CHECK(c.put("x", Counted(1)) == nullptr);
        CHECK(c.put("y", Counted(2)) == nullptr);
        CHECK(c.put("z", Counted(3)) == nullptr);
        CHECK_EQ(c.size(), std::size_t(0));
        CHECK(!c.contains("x"));
        CHECK(c.keys().empty());
        CHECK_EQ(Counted::live, 0);
        CHECK_EQ(c.evictions(), std::size_t(0));
        c.set_capacity(2);
        CHECK(c.put("x", Counted(4)) != nullptr);
        CHECK_EQ(c.size(), std::size_t(1));
        CHECK_EQ(Counted::live, 1);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(shrinking_forgets_the_evicted_keys) {
    TextCache c(5);
    for (char k = 'a'; k <= 'e'; ++k) c.put(std::string(1, k), big(k));
    c.get("b");
    c.get("a");
    c.set_capacity(2);
    CHECK(c.keys() == (Keys{"a", "b"}));
    CHECK_EQ(c.evictions(), std::size_t(3));
    CHECK(c.get("c") == nullptr);
    CHECK(c.get("d") == nullptr);
    CHECK(c.peek("e") == nullptr);
    CHECK(!c.erase("e"));
    CHECK_EQ(c.size(), std::size_t(2));
    c.put("f", big('f'));
    CHECK(c.keys() == (Keys{"f", "a"}));
    CHECK(c.get("b") == nullptr);
    c.set_capacity(0);
    CHECK_EQ(c.size(), std::size_t(0));
    CHECK(c.get("a") == nullptr);
    CHECK(c.put("g", "gee") == nullptr);
    CHECK_EQ(c.evictions(), std::size_t(6));
}

TEST(the_hook_sees_every_eviction_in_order) {
    std::vector<std::string> seen;
    TextCache c(3);
    c.set_hook([&](const std::string& k, const std::string& v) { seen.push_back(k + "=" + v); });
    c.put("a", big('1'));
    c.put("b", "2");
    c.put("c", "3");
    c.put("d", "4");
    CHECK(seen == (Keys{"a=" + big('1')}));
    c.erase("b");
    c.put("c", "33");
    auto popped = c.pop_oldest();
    CHECK(popped && popped->first == "d");
    CHECK_EQ(seen.size(), std::size_t(1));
    c.put("x", big('x'));
    c.put("y", "why");
    c.set_capacity(1);
    CHECK(seen == (Keys{"a=" + big('1'), "c=33", "x=" + big('x')}));
    c.clear();
    CHECK_EQ(seen.size(), std::size_t(3));
    CHECK_EQ(c.evictions(), std::size_t(3));
    c.put("p", "1");
    c.put("q", "2");
    CHECK(seen.back() == "p=1");
}

TEST(a_copy_is_a_separate_cache) {
    auto* orig = new TextCache(3);
    orig->put("a", big('a'));
    orig->put("b", big('b'));
    orig->put("c", big('c'));
    orig->get("a");
    TextCache copy(*orig);
    CHECK(copy.keys() == orig->keys());
    CHECK_EQ(copy.capacity(), std::size_t(3));
    copy.put("d", "4");
    CHECK(orig->contains("b"));
    CHECK(!copy.contains("b"));
    copy.get("c");
    CHECK(orig->keys() == (Keys{"a", "c", "b"}));
    CHECK(copy.keys() == (Keys{"c", "d", "a"}));
    *copy.get("a") = "changed";
    CHECK_EQ(*orig->peek("a"), big('a'));
    delete orig;
    CHECK_EQ(*copy.get("a"), std::string("changed"));
    CHECK(copy.erase("d"));
    CHECK(copy.keys() == (Keys{"a", "c"}));
}

TEST(copies_keep_counters_and_hook) {
    int calls = 0;
    Cache c(1);
    c.set_hook([&](const std::string&, const int&) { ++calls; });
    c.put("a", 1);
    c.put("b", 2);
    Cache d(c);
    CHECK_EQ(d.evictions(), std::size_t(1));
    d.put("c", 3);
    CHECK_EQ(calls, 2);
    CHECK_EQ(d.evictions(), std::size_t(2));
    CHECK_EQ(c.evictions(), std::size_t(1));
    CHECK(c.keys() == (Keys{"b"}));
    CHECK(d.keys() == (Keys{"c"}));
}

TEST(copy_assignment_replaces_and_survives_self_assignment) {
    {
        LruCache<std::string, Counted> a(2), b(3);
        a.put("x", Counted(1));
        a.put("y", Counted(2));
        b.put("p", Counted(7));
        b.put("q", Counted(8));
        b.put("r", Counted(9));
        b = a;
        CHECK_EQ(b.capacity(), std::size_t(2));
        CHECK(b.keys() == (Keys{"y", "x"}));
        CHECK_EQ(Counted::live, 4);
        a.put("z", Counted(3));
        CHECK(!a.contains("x"));
        CHECK_EQ(b.peek("x")->value, 1);
        LruCache<std::string, Counted>& self = b;
        b = self;
        CHECK(b.keys() == (Keys{"y", "x"}));
        CHECK_EQ(b.get("x")->value, 1);
        CHECK(b.keys() == (Keys{"x", "y"}));
        CHECK_EQ(Counted::live, 4);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(moving_leaves_the_source_empty) {
    int calls = 0;
    Cache src(3);
    src.set_hook([&](const std::string&, const int&) { ++calls; });
    src.put("a", 1);
    src.put("b", 2);
    src.put("c", 3);
    src.put("d", 4);
    Cache moved(std::move(src));
    CHECK(moved.keys() == (Keys{"d", "c", "b"}));
    CHECK_EQ(moved.capacity(), std::size_t(3));
    CHECK_EQ(moved.evictions(), std::size_t(1));
    CHECK_EQ(src.size(), std::size_t(0));
    CHECK_EQ(src.capacity(), std::size_t(0));
    CHECK_EQ(src.evictions(), std::size_t(0));
    CHECK(src.get("c") == nullptr);
    CHECK(src.put("q", 1) == nullptr);
    moved.put("e", 5);
    CHECK_EQ(calls, 2);
    src.set_capacity(2);
    src.put("q", 1);
    src.put("r", 2);
    src.put("s", 3);
    CHECK_EQ(calls, 2);
    CHECK(src.keys() == (Keys{"s", "r"}));
}

TEST(move_assignment_and_self_move) {
    {
        LruCache<std::string, Counted> a(2), b(4);
        a.put("x", Counted(1));
        a.put("y", Counted(2));
        b.put("p", Counted(7));
        b.put("q", Counted(8));
        b.put("r", Counted(9));
        b = std::move(a);
        CHECK(b.keys() == (Keys{"y", "x"}));
        CHECK_EQ(b.capacity(), std::size_t(2));
        CHECK_EQ(Counted::live, 2);
        CHECK_EQ(a.size(), std::size_t(0));
        CHECK(a.get("x") == nullptr);
        CHECK_EQ(a.capacity(), std::size_t(0));
        LruCache<std::string, Counted>& self = b;
        b = std::move(self);
        CHECK(b.keys() == (Keys{"y", "x"}));
        CHECK_EQ(b.get("x")->value, 1);
        CHECK_EQ(Counted::live, 2);
        a.set_capacity(1);
        a.put("n", Counted(5));
        CHECK_EQ(Counted::live, 3);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(every_value_is_destroyed_exactly_once) {
    {
        LruCache<int, Counted> c(3);
        for (int i = 0; i < 40; ++i) {
            c.put(i % 7, Counted(i));
            if (i % 3 == 0) c.get((i + 2) % 7);
            CHECK_EQ(Counted::live, static_cast<int>(c.size()));
        }
        c.set_capacity(1);
        CHECK_EQ(Counted::live, 1);
        {
            auto popped = c.pop_oldest();
            CHECK(popped.has_value());
            CHECK_EQ(Counted::live, 1);
            CHECK_EQ(c.size(), std::size_t(0));
        }
        CHECK_EQ(Counted::live, 0);
        c.set_capacity(3);
        c.put(1, Counted(1));
        c.put(2, Counted(2));
        c.put(1, Counted(3));
        CHECK_EQ(Counted::live, 2);
        CHECK_EQ(c.peek(1)->value, 3);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(lookups_that_miss_change_nothing) {
    Cache c(3);
    CHECK(!c.pop_oldest().has_value());
    CHECK(!c.erase("none"));
    c.put("a", 1);
    c.put("b", 2);
    c.put("c", 3);
    CHECK(c.get("zz") == nullptr);
    CHECK(c.peek("zz") == nullptr);
    CHECK(!c.contains("zz"));
    CHECK(!c.erase("zz"));
    CHECK(c.keys() == (Keys{"c", "b", "a"}));
    c.peek("a");
    c.contains("a");
    c.put("d", 4);
    CHECK(c.keys() == (Keys{"d", "c", "b"}));
}

TEST(random_use_matches_a_model) {
    std::mt19937 gen(4242);
    Cache c(4);
    std::vector<std::pair<std::string, int>> model;  // most recent first
    std::size_t cap = 4, ev = 0, hooked = 0;
    c.set_hook([&](const std::string&, const int&) { ++hooked; });
    auto find = [&](const std::string& k) {
        return std::find_if(model.begin(), model.end(), [&](const auto& e) { return e.first == k; });
    };
    for (int step = 0; step < 5000; ++step) {
        const std::string k = "key-" + std::to_string(gen() % 10) + std::string(24, 'x');
        const unsigned op = gen() % 12;
        if (op < 4) {
            const int v = static_cast<int>(gen() % 1000);
            int* p = c.put(k, v);
            auto it = find(k);
            if (it != model.end()) {
                model.erase(it);
                model.insert(model.begin(), {k, v});
            } else if (cap > 0) {
                if (model.size() >= cap) {
                    model.pop_back();
                    ++ev;
                }
                model.insert(model.begin(), {k, v});
            }
            if (cap == 0) {
                CHECK(p == nullptr);
            } else {
                CHECK(p != nullptr && *p == v);
            }
        } else if (op < 7) {
            int* p = c.get(k);
            auto it = find(k);
            if (it == model.end()) {
                CHECK(p == nullptr);
            } else {
                CHECK(p != nullptr && *p == it->second);
                auto e = *it;
                model.erase(it);
                model.insert(model.begin(), e);
            }
        } else if (op == 7) {
            const int* p = c.peek(k);
            auto it = find(k);
            CHECK((p == nullptr) == (it == model.end()));
        } else if (op == 8) {
            auto it = find(k);
            const bool had = it != model.end();
            CHECK_EQ(c.erase(k), had);
            if (had) model.erase(it);
        } else if (op == 9) {
            auto p = c.pop_oldest();
            if (model.empty()) {
                CHECK(!p.has_value());
            } else {
                CHECK(p.has_value() && p->first == model.back().first && p->second == model.back().second);
                model.pop_back();
            }
        } else if (op == 10) {
            cap = gen() % 6;
            c.set_capacity(cap);
            while (model.size() > cap) {
                model.pop_back();
                ++ev;
            }
        } else if (step % 5 == 0) {
            c.clear();
            model.clear();
        }
        CHECK_EQ(c.size(), model.size());
        Keys want;
        for (const auto& e : model) want.push_back(e.first);
        CHECK(c.keys() == want);
        CHECK_EQ(c.evictions(), ev);
        CHECK_EQ(hooked, ev);
    }
}

TEST_MAIN
