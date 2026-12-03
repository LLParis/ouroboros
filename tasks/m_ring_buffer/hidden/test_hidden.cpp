#include <deque>
#include <random>
#include <string>
#include <vector>

#include "history.hpp"
#include "mini_test.hpp"

using Strings = std::vector<std::string>;

static std::string text(int i) { return "a-value-long-enough-to-live-on-the-heap-" + std::to_string(i); }

struct Tracked {
    static inline int live = 0;
    int id;
    explicit Tracked(int i) : id(i) { ++live; }
    Tracked(const Tracked& o) : id(o.id) { ++live; }
    Tracked(Tracked&& o) noexcept : id(o.id) { ++live; }
    Tracked& operator=(const Tracked&) = default;
    ~Tracked() { --live; }
};

TEST(zero_capacity_stores_nothing) {
    Ring<std::string> a(0, FullPolicy::Overwrite), b(0, FullPolicy::Reject);
    CHECK(!a.push_back("x"));
    CHECK(!a.push_front("x"));
    CHECK(!b.push_back("x"));
    CHECK_EQ(a.size() + b.size(), std::size_t(0));
    CHECK(!a.pop_back().has_value());
    CHECK_EQ(a.dropped(), std::size_t(0));
}

TEST(push_front_overwrites_back_every_capacity) {
    for (std::size_t cap = 1; cap <= 9; ++cap) {
        Ring<std::string> r(cap, FullPolicy::Overwrite);
        std::deque<std::string> model;
        for (int i = 0; i < 40; ++i) {
            r.push_front(text(i));
            model.push_front(text(i));
            if (model.size() > cap) model.pop_back();
            CHECK(r.to_vector() == Strings(model.begin(), model.end()));
        }
        CHECK_EQ(r.dropped(), std::size_t(40 - cap));
    }
}

TEST(assignment_carries_policy) {
    Ring<std::string> source(2, FullPolicy::Overwrite), target(5, FullPolicy::Reject);
    target = source;
    CHECK(target.policy() == FullPolicy::Overwrite);
    CHECK_EQ(target.capacity(), std::size_t(2));
    for (int i = 0; i < 3; ++i) CHECK(target.push_back(text(i)));
    CHECK_EQ(target.dropped(), std::size_t(1));
    Ring<std::string> strict(2, FullPolicy::Reject);
    target = std::move(strict);
    CHECK(target.policy() == FullPolicy::Reject);
    CHECK_EQ(target.dropped(), std::size_t(0));
}

TEST(copy_assign_of_wrapped_ring) {
    Ring<std::string> a(3, FullPolicy::Overwrite);
    for (int i = 0; i < 7; ++i) a.push_back(text(i));
    Ring<std::string> b(1, FullPolicy::Reject);
    b = a;
    CHECK_EQ(b.dropped(), std::size_t(4));
    a.push_back(text(7));
    CHECK(b.to_vector() == (Strings{text(4), text(5), text(6)}));
    CHECK(*b.pop_back() == text(6));
    CHECK(*b.pop_front() == text(4));
}

TEST(moved_from_ring_stays_usable) {
    Ring<std::string> a(3, FullPolicy::Overwrite);
    for (int i = 0; i < 5; ++i) a.push_back(text(i));
    Ring<std::string> b(std::move(a));
    CHECK_EQ(a.size(), std::size_t(0));
    CHECK_EQ(a.capacity(), std::size_t(0));
    CHECK_EQ(a.dropped(), std::size_t(0));
    CHECK(!a.push_back("x"));
    CHECK(!a.pop_front().has_value());
    CHECK(b.to_vector() == (Strings{text(2), text(3), text(4)}));
    a = b;
    CHECK_EQ(a.size(), std::size_t(3));
}

TEST(resize_keeps_elements_nearest_back) {
    Ring<std::string> r(5, FullPolicy::Reject);
    for (int i = 0; i < 5; ++i) r.push_back(text(i));
    r.pop_front();
    r.pop_front();
    r.push_back(text(5));
    r.resize(2);
    CHECK(r.to_vector() == (Strings{text(4), text(5)}));
    CHECK_EQ(r.dropped(), std::size_t(2));
    CHECK_EQ(r.capacity(), std::size_t(2));
    r.resize(4);
    CHECK(r.push_back(text(6)));
    CHECK(r.to_vector() == (Strings{text(4), text(5), text(6)}));
}

TEST(every_element_destroyed_exactly_once) {
    Tracked::live = 0;
    {
        Ring<Tracked> r(3, FullPolicy::Overwrite);
        for (int i = 0; i < 10; ++i) {
            if (i % 3 == 0) r.push_front(Tracked(i));
            else r.push_back(Tracked(i));
        }
        CHECK_EQ(Tracked::live, 3);
        r.pop_back();
        CHECK_EQ(Tracked::live, 2);
        Ring<Tracked> copy = r;
        CHECK_EQ(Tracked::live, 4);
        r.resize(1);
        CHECK_EQ(Tracked::live, 3);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(history_dedupes_only_the_newest) {
    History h(3);
    h.add("same");
    h.add("same");
    h.add("other");
    h.add("same");
    CHECK(h.recent(9) == (Strings{"same", "other", "same"}));
    CHECK(h.recent(1) == (Strings{"same"}));
    CHECK(h.undo() == "same");
    CHECK(h.undo() == "other");
    CHECK(h.undo() == "same");
    CHECK(h.undo().empty());
}

static void random_run(std::size_t cap, FullPolicy policy, unsigned seed) {
    std::mt19937 gen(seed);
    Ring<std::string> r(cap, policy);
    std::deque<std::string> model;
    std::size_t limit = cap, dropped = 0;
    for (int step = 0; step < 1200; ++step) {
        std::string v = text(step);
        switch (gen() % 8) {
            case 0: case 1: case 2: {
                bool stored = limit > 0 && (model.size() < limit || policy == FullPolicy::Overwrite);
                CHECK_EQ(r.push_back(v), stored);
                if (stored) {
                    if (model.size() == limit) { model.pop_front(); ++dropped; }
                    model.push_back(v);
                }
                break;
            }
            case 3: case 4: {
                bool stored = limit > 0 && (model.size() < limit || policy == FullPolicy::Overwrite);
                CHECK_EQ(r.push_front(v), stored);
                if (stored) {
                    if (model.size() == limit) { model.pop_back(); ++dropped; }
                    model.push_front(v);
                }
                break;
            }
            case 5: {
                auto got = r.pop_front();
                CHECK_EQ(got.has_value(), !model.empty());
                if (got) { CHECK(*got == model.front()); model.pop_front(); }
                break;
            }
            case 6: {
                auto got = r.pop_back();
                CHECK_EQ(got.has_value(), !model.empty());
                if (got) { CHECK(*got == model.back()); model.pop_back(); }
                break;
            }
            default: {
                Ring<std::string> copy = r;
                r = std::move(copy);
                if (step % 16 == 7) {
                    limit = gen() % 9;
                    r.resize(limit);
                    while (model.size() > limit) { model.pop_front(); ++dropped; }
                }
                break;
            }
        }
        CHECK(r.to_vector() == Strings(model.begin(), model.end()));
        CHECK_EQ(r.dropped(), dropped);
        CHECK_EQ(r.capacity(), limit);
    }
}

TEST(matches_deque_under_random_load) {
    unsigned seed = 11;
    for (std::size_t cap : {1, 2, 3, 4, 5, 6, 7, 11}) {
        random_run(cap, FullPolicy::Overwrite, seed++);
        random_run(cap, FullPolicy::Reject, seed++);
    }
}

TEST_MAIN

