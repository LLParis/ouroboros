#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "counted.hpp"
#include "mini_test.hpp"
#include "robin_map.hpp"

static std::string text(int i) { return "hidden map value number " + std::to_string(i) + ", long enough for the heap"; }

using Bucketed = RobinMap<int, int, BucketHash>;

// Checks the layout rules of robin_map.hpp and returns the number of elements.
template <class M>
static std::size_t check_layout(const M& m) {
    std::size_t cap = m.capacity(), count = 0;
    if (cap == 0) return 0;
    CHECK(cap >= 8 && (cap & (cap - 1)) == 0);
    for (std::size_t s = 0; s < cap; ++s) {
        std::size_t d = m.distance_at(s);
        if (d == M::npos) continue;
        ++count;
        std::size_t home = BucketHash()(m.key_at(s)) & (cap - 1);
        CHECK_EQ((home + d) & (cap - 1), s);
        if (d > 0) {
            std::size_t before = m.distance_at((s + cap - 1) & (cap - 1));
            CHECK(before != M::npos);
            CHECK(before + 1 >= d);
        }
    }
    CHECK_EQ(count, m.size());
    return count;
}

TEST(erase_at_the_end_of_the_table) {
    Bucketed m;
    for (int k : {700, 701, 702}) m.insert(k, k);  // slots 7, 0, 1
    CHECK_EQ(m.distance_at(0), std::size_t(1));
    CHECK(m.erase(700));
    CHECK(m.contains(701));
    CHECK(m.contains(702));
    CHECK_EQ(m.distance_at(7), std::size_t(0));
    CHECK_EQ(m.distance_at(0), std::size_t(1));
    CHECK_EQ(m.distance_at(1), Bucketed::npos);
    check_layout(m);
    CHECK(m.erase(701));
    CHECK_EQ(*m.find(702), 702);
    CHECK_EQ(m.distance_at(0), Bucketed::npos);
    CHECK(m.erase(702));
    CHECK_EQ(m.distance_at(7), Bucketed::npos);
    CHECK_EQ(m.capacity(), std::size_t(8));
}

TEST(erase_shifts_runs_across_the_wrap) {
    Bucketed m;
    for (int k : {600, 601, 700, 602, 701, 0}) m.insert(k, k);
    check_layout(m);
    CHECK(m.erase(600));
    check_layout(m);
    for (int k : {601, 700, 602, 701, 0}) CHECK(m.contains(k));
    CHECK(m.erase(700));
    check_layout(m);
    for (int k : {601, 602, 701, 0}) CHECK_EQ(*m.find(k), k);
    CHECK(!m.contains(700));
    CHECK_EQ(m.size(), std::size_t(4));
}

TEST(layout_rules_hold_through_random_use) {
    std::mt19937 gen(97531);
    Bucketed m;
    std::map<int, int> model;
    for (int step = 0; step < 6000; ++step) {
        int key = static_cast<int>(gen() % 40) * 100 + static_cast<int>(gen() % 12);
        if (gen() % 5 < 3) {
            bool fresh = model.emplace(key, step).second;
            auto got = m.insert(key, step);
            CHECK_EQ(got.second, fresh);
            CHECK_EQ(*got.first, model[key]);
        } else {
            CHECK_EQ(m.erase(key), model.erase(key) == 1);
        }
        if (step % 25 == 0) check_layout(m);
        int probe = static_cast<int>(gen() % 40) * 100 + static_cast<int>(gen() % 12);
        auto it = model.find(probe);
        const int* v = m.find(probe);
        CHECK_EQ(v != nullptr, it != model.end());
        if (v) CHECK_EQ(*v, it->second);
        CHECK_EQ(m.size(), model.size());
    }
    check_layout(m);
    for (const auto& kv : model) CHECK_EQ(*m.find(kv.first), kv.second);
}

TEST(a_present_key_never_grows_the_map) {
    RobinMap<int, std::string> m;
    for (int i = 0; i < 6; ++i) m.insert(i, text(i));
    CHECK_EQ(m.capacity(), std::size_t(8));
    const std::string* where = m.find(3);
    for (int i = 0; i < 6; ++i) {
        auto again = m.insert(i, text(100 + i));
        CHECK(!again.second);
        CHECK(*again.first == text(i));
    }
    CHECK_EQ(m.capacity(), std::size_t(8));
    CHECK(m.find(3) == where);
    m.insert(6, text(6));
    CHECK_EQ(m.capacity(), std::size_t(16));
    for (int i = 7; i < 12; ++i) m.insert(i, text(i));
    for (int i = 0; i < 12; ++i) CHECK(!m.insert(i, text(0)).second);
    CHECK_EQ(m.capacity(), std::size_t(16));
    CHECK_EQ(m.size(), std::size_t(12));
}

TEST(inserting_a_stored_value_under_a_new_key) {
    RobinMap<int, std::string> m;
    for (int i = 0; i < 6; ++i) m.insert(i, text(i));
    m.insert(6, *m.find(0));  // grows 8 -> 16
    CHECK_EQ(m.capacity(), std::size_t(16));
    CHECK(*m.find(6) == text(0));
    CHECK(*m.find(0) == text(0));
    for (int i = 7; i < 12; ++i) m.insert(i, *m.find(i - 6));
    m.insert(12, *m.find(11));  // grows 16 -> 32
    CHECK(*m.find(12) == text(5));
    RobinMap<std::string, std::string> s;
    s.insert(text(1), text(1));
    for (int i = 2; i < 40; ++i) {
        const std::string* prev = s.find(text(i - 1));
        CHECK(prev != nullptr);
        s.insert(text(i), *prev);
    }
    for (int i = 1; i < 40; ++i) CHECK(*s.find(text(i)) == text(1));
}

TEST(inserting_a_stored_key_and_colliding_values) {
    RobinMap<int, std::string, BucketHash> m;
    for (int k : {300, 301, 302}) m.insert(k, text(k));
    m.insert(200, *m.find(302));  // lands before the run and may push it along
    m.insert(303, *m.find(300));
    CHECK(*m.find(200) == text(302));
    CHECK(*m.find(303) == text(300));
    for (int k : {300, 301, 302}) CHECK(*m.find(k) == text(k));
    Bucketed b;
    for (int k : {100, 101}) b.insert(k, k);
    for (int i = 0; i < 20; ++i) b.insert(b.key_at(1) + 2 + i, *b.find(100));
    CHECK_EQ(b.size(), std::size_t(22));
    for (int i = 0; i < 20; ++i) CHECK_EQ(*b.find(102 + i), 100);
    check_layout(b);
}

TEST(a_throwing_copy_changes_nothing) {
    Counted::live = 0;
    {
        RobinMap<int, Counted> m;
        for (int i = 0; i < 6; ++i) m.insert(i, Counted(i));
        const Counted* where = m.find(2);
        Counted extra(99);
        Counted::fuse = 1;
        bool threw = false;
        try { m.insert(50, extra); } catch (const std::runtime_error&) { threw = true; }
        Counted::fuse = 0;
        CHECK(threw);
        CHECK_EQ(m.capacity(), std::size_t(8));
        CHECK_EQ(m.size(), std::size_t(6));
        CHECK(m.find(2) == where);
        CHECK(!m.contains(50));
        CHECK_EQ(Counted::live, 7);
        m.insert(50, extra);
        CHECK_EQ(m.capacity(), std::size_t(16));
        RobinMap<int, Counted> target;
        target.insert(1000, Counted(1000));
        Counted::fuse = 4;
        threw = false;
        try { target = m; } catch (const std::runtime_error&) { threw = true; }
        Counted::fuse = 0;
        CHECK(threw);
        CHECK_EQ(target.size(), std::size_t(1));
        CHECK_EQ(target.find(1000)->value, 1000);
        CHECK_EQ(Counted::live, 9);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(clear_leaves_an_empty_usable_table) {
    Counted::live = 0;
    {
        RobinMap<int, Counted, BucketHash> m;
        for (int i = 0; i < 20; ++i) m.insert(i * 100 + i, Counted(i));
        std::size_t cap = m.capacity();
        m.clear();
        CHECK_EQ(Counted::live, 0);
        CHECK_EQ(m.size(), std::size_t(0));
        CHECK_EQ(m.capacity(), cap);
        for (std::size_t s = 0; s < cap; ++s) CHECK_EQ(m.distance_at(s), m.npos);
        CHECK(!m.contains(303));
        CHECK(!m.erase(303));
        for (int i = 0; i < 10; ++i) CHECK(m.insert(i * 100 + i, Counted(100 + i)).second);
        CHECK_EQ(m.find(303)->value, 103);
        CHECK_EQ(Counted::live, 10);
        CHECK_EQ(m.capacity(), cap);
        check_layout(m);
        m.clear();
        m.clear();
        CHECK_EQ(Counted::live, 0);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(a_moved_from_map_is_empty_and_usable) {
    Counted::live = 0;
    {
        RobinMap<int, Counted> a;
        for (int i = 0; i < 10; ++i) a.insert(i, Counted(i));
        const Counted* where = a.find(4);
        RobinMap<int, Counted> b(std::move(a));
        CHECK_EQ(a.size(), std::size_t(0));
        CHECK_EQ(a.capacity(), std::size_t(0));
        CHECK(a.find(4) == nullptr);
        CHECK(!a.erase(4));
        CHECK(b.find(4) == where);
        CHECK_EQ(Counted::live, 10);
        a.insert(1, Counted(77));
        CHECK_EQ(a.capacity(), std::size_t(8));
        CHECK_EQ(a.find(1)->value, 77);
        CHECK_EQ(b.find(1)->value, 1);
        CHECK_EQ(Counted::live, 11);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(move_and_self_assignment) {
    Counted::live = 0;
    {
        RobinMap<int, Counted> a, b;
        for (int i = 0; i < 10; ++i) a.insert(i, Counted(i));
        for (int i = 0; i < 3; ++i) b.insert(100 + i, Counted(100 + i));
        a = std::move(b);
        CHECK_EQ(Counted::live, 3);
        CHECK_EQ(a.size(), std::size_t(3));
        CHECK_EQ(b.size(), std::size_t(0));
        CHECK_EQ(b.capacity(), std::size_t(0));
        RobinMap<int, Counted>& same = a;
        a = std::move(same);
        CHECK_EQ(a.find(101)->value, 101);
        const Counted* where = a.find(102);
        a = same;
        CHECK(a.find(102) == where);
        CHECK_EQ(Counted::live, 3);
        SlotTable<int> t(4), u(8);
        t.mark(2) = 5;
        SlotTable<int>& same_table = t;
        t = std::move(same_table);
        CHECK_EQ(t.capacity(), std::size_t(4));
        CHECK_EQ(t.mark(2), std::uint32_t(5));
        u = std::move(t);
        CHECK_EQ(t.capacity(), std::size_t(0));
        CHECK_EQ(u.mark(2), std::uint32_t(5));
        SlotTable<int> v(std::move(u));
        CHECK_EQ(u.capacity(), std::size_t(0));
        CHECK_EQ(v.capacity(), std::size_t(4));
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(copies_have_the_reserved_capacity) {
    RobinMap<int, int> a;
    a.reserve(1000);
    for (int i = 0; i < 7; ++i) a.insert(i, i);
    RobinMap<int, int> b(a);
    CHECK_EQ(b.capacity(), std::size_t(16));
    CHECK_EQ(b.size(), std::size_t(7));
    a.erase(0);
    RobinMap<int, int> c(a);
    CHECK_EQ(c.capacity(), std::size_t(8));
    RobinMap<int, int> none;
    RobinMap<int, int> d(none);
    CHECK_EQ(d.capacity(), std::size_t(0));
    d = a;
    CHECK_EQ(d.capacity(), std::size_t(8));
    CHECK_EQ(*d.find(6), 6);
}

TEST(reserve_picks_the_smallest_capacity) {
    struct Row { std::size_t n, cap; };
    const Row rows[] = {{1, 8}, {6, 8}, {7, 16}, {12, 16}, {13, 32}, {24, 32}, {25, 64}, {96, 128}, {97, 256}, {768, 1024}, {769, 2048}};
    for (const Row& r : rows) {
        RobinMap<int, int> m;
        m.reserve(0);
        CHECK_EQ(m.capacity(), std::size_t(0));
        m.reserve(r.n);
        CHECK_EQ(m.capacity(), r.cap);
        for (std::size_t i = 0; i < r.n; ++i) m.insert(static_cast<int>(i), 0);
        CHECK_EQ(m.capacity(), r.cap);
        m.insert(-1, 0);
        CHECK_EQ(m.capacity(), r.n * 4 == r.cap * 3 ? r.cap * 2 : r.cap);
    }
}

TEST(reserve_rejects_impossible_sizes) {
    RobinMap<int, int> m;
    m.insert(1, 1);
    const std::size_t two62 = std::size_t(1) << 62;
    for (std::size_t n : {two62 + 3, two62 * 2 + 1, two62 * 3 + 2, two62 + 6, RobinMap<int, int>::max_size() + 1}) {
        bool threw = false;
        try { m.reserve(n); } catch (const std::length_error&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(m.capacity(), std::size_t(8));
        CHECK_EQ(*m.find(1), 1);
    }
    CHECK_EQ((RobinMap<int, int>::max_size()), (std::size_t(3) << 38));
}

TEST_MAIN

