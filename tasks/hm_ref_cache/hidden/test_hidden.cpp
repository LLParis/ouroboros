#include <algorithm>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "asset.hpp"
#include "asset_cache.hpp"
#include "mini_test.hpp"
#include "ref.hpp"

using Names = std::vector<std::string>;

static Ref<Asset> item(const std::string& name, std::size_t bytes = 1) { return make_ref<Asset>(name, bytes); }

static AssetCache::Loader counting_loader() {
    return [](const std::string& name) { return make_ref<Asset>(name, 7); };
}

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

static Ref<Asset> chain(int length) {
    Ref<Asset> head = item("n0");
    Ref<Asset> tail = head;
    for (int i = 1; i < length; ++i) {
        Ref<Asset> next = item("n" + std::to_string(i));
        tail->add_dependency(next);
        tail = next;
    }
    return head;
}

TEST(copy_assignment_from_any_source) {
    {
        Ref<Asset> a = item("solo");
        Ref<Asset>& same = a;
        a = same;
        CHECK_EQ(Asset::live(), 1);
        CHECK_EQ(a->use_count(), std::size_t(1));
        CHECK_EQ(a->name(), std::string("solo"));
        Ref<Asset> cur = chain(6);
        while (!cur->dependencies().empty()) cur = cur->dependencies().front();
        CHECK_EQ(cur->name(), std::string("n5"));
        CHECK_EQ(cur->use_count(), std::size_t(1));
        CHECK_EQ(Asset::live(), 2);
        Ref<Asset> none;
        cur = none;
        CHECK(!cur);
        CHECK_EQ(Asset::live(), 1);
    }
    CHECK_EQ(Asset::live(), 0);
}

TEST(move_assignment_from_any_source) {
    {
        Ref<Asset> a = item("solo");
        Ref<Asset>& same = a;
        a = std::move(same);
        CHECK(static_cast<bool>(a));
        CHECK_EQ(Asset::live(), 1);
        CHECK_EQ(a->use_count(), std::size_t(1));
        Ref<Asset> b = item("other");
        Asset* raw = b.get();
        a = std::move(b);
        CHECK(!b);
        CHECK(a.get() == raw);
        CHECK_EQ(a->use_count(), std::size_t(1));
        CHECK_EQ(Asset::live(), 1);
        // The last handle to a node takes over a Ref that lives inside that node.
        struct Node : RefBase {
            Ref<Node> next;
            int id = 0;
        };
        Ref<Node> cur = make_ref<Node>();
        cur->next = make_ref<Node>();
        cur->next->id = 1;
        cur->next->next = make_ref<Node>();
        cur->next->next->id = 2;
        cur = std::move(cur->next);
        CHECK_EQ(cur->id, 1);
        cur = std::move(cur->next);
        CHECK_EQ(cur->id, 2);
        CHECK_EQ(cur->use_count(), std::size_t(1));
        CHECK(!cur->next);
    }
    CHECK_EQ(Asset::live(), 0);
}

TEST(a_weak_handle_never_reaches_a_dead_object) {
    Weak<Asset> w;
    CHECK(w.expired());
    CHECK(!w.lock());
    Weak<Asset> from_empty{Ref<Asset>()};
    CHECK(from_empty.expired());
    for (int round = 0; round < 3; ++round) {
        Ref<Asset> a = item("mortal");
        w = Weak<Asset>(a);
        {
            Ref<Asset> locked = w.lock();
            CHECK(locked == a);
            CHECK_EQ(a->use_count(), std::size_t(2));
        }
        a.reset();
        CHECK(w.expired());
        CHECK(!w.lock());
        CHECK_EQ(Asset::live(), 0);
    }
}

struct Watcher : RefBase {
    Weak<Watcher> self;
    bool* saw_expired;
    explicit Watcher(bool* out) : saw_expired(out) {}
    ~Watcher() override { *saw_expired = self.expired() && !self.lock(); }
};

TEST(weak_handles_are_expired_while_the_destructor_runs) {
    bool saw = false;
    {
        Ref<Watcher> w = make_ref<Watcher>(&saw);
        w->self = Weak<Watcher>(w);
        CHECK(!w->self.expired());
    }
    CHECK(saw);
}

TEST(copies_of_a_weak_handle_are_independent_holders) {
    Ref<Asset> a = item("shared");
    Weak<Asset> first(a);
    {
        Weak<Asset> second = first;
        Weak<Asset> third;
        third = second;
        CHECK(third.lock() == a);
    }
    {
        std::vector<Weak<Asset>> many(5, first);
        many.resize(2);
        many.push_back(std::move(many.front()));
        CHECK(!many.back().expired());
    }
    CHECK(first.lock() == a);
    Weak<Asset> late = first;
    a.reset();
    CHECK(first.expired());
    CHECK(late.expired());
    Weak<Asset> later = late;
    CHECK(!later.lock());
    late = Weak<Asset>();
    CHECK(later.expired());
    CHECK_EQ(Asset::live(), 0);
}

TEST(weak_handles_made_separately_agree) {
    Ref<Asset> a = item("twice");
    Ref<Asset> alias = a;
    Weak<Asset> w1(a);
    Weak<Asset> w2(alias);
    Weak<Asset> w3(w1.lock());
    CHECK(w1.lock() == a && w2.lock() == a && w3.lock() == a);
    alias.reset();
    CHECK(!w2.expired());
    a.reset();
    CHECK(w1.expired());
    CHECK(w2.expired());
    CHECK(w3.expired());
    CHECK(!w1.lock() && !w2.lock() && !w3.lock());
    for (int i = 0; i < 20; ++i) {
        Ref<Asset> b = item("loop");
        Weak<Asset> x(b), y(b);
        if (i % 2) b.reset();
        CHECK_EQ(x.expired(), y.expired());
    }
    CHECK_EQ(Asset::live(), 0);
}

TEST(hits_refresh_pins_at_every_position) {
    AssetCache cache(3, counting_loader());
    cache.load("a");
    cache.load("b");
    cache.load("c");
    cache.load("c");
    CHECK(cache.pinned_names() == (Names{"c", "b", "a"}));
    cache.load("b");
    CHECK(cache.pinned_names() == (Names{"b", "c", "a"}));
    cache.load("a");
    CHECK(cache.pinned_names() == (Names{"a", "b", "c"}));
    cache.load("d");
    CHECK(cache.pinned_names() == (Names{"d", "a", "b"}));
    CHECK(!cache.alive("c"));
    CHECK_EQ(cache.loads(), std::size_t(4));
    CHECK_EQ(Asset::live(), 3);
}

TEST(a_failed_load_leaves_the_cache_as_it_was) {
    int calls = 0;
    AssetCache cache(2, [&](const std::string& name) -> Ref<Asset> {
        ++calls;
        if (name == "boom") throw std::out_of_range("no such file");
        if (name == "void") return Ref<Asset>();
        return make_ref<Asset>(name, 3);
    });
    cache.load("x");
    cache.load("y");
    CHECK(throws<std::out_of_range>([&] { cache.load("boom"); }));
    CHECK(throws<std::runtime_error>([&] { cache.load("void"); }));
    CHECK_EQ(calls, 4);
    CHECK_EQ(cache.tracked(), std::size_t(2));
    CHECK_EQ(cache.loads(), std::size_t(2));
    CHECK(cache.pinned_names() == (Names{"y", "x"}));
    CHECK(!cache.alive("boom"));
    CHECK_EQ(cache.purge(), std::size_t(0));
    CHECK_EQ(cache.alive_count(), std::size_t(2));
}

TEST(shrinking_the_cache_drops_the_oldest_pins) {
    AssetCache cache(4, counting_loader());
    for (const char* name : {"a", "b", "c", "d"}) cache.load(name);
    cache.load("b");
    cache.set_capacity(2);
    CHECK(cache.pinned_names() == (Names{"b", "d"}));
    CHECK_EQ(Asset::live(), 2);
    cache.set_capacity(5);
    cache.load("e");
    CHECK(cache.pinned_names() == (Names{"e", "b", "d"}));
    Ref<Asset> held = cache.load("d");
    cache.set_capacity(0);
    CHECK(cache.pinned_names().empty());
    CHECK_EQ(Asset::live(), 1);
    CHECK(cache.load("d") == held);
    CHECK(cache.pinned_names().empty());
    cache.load("f");
    CHECK(!cache.alive("f"));
    CHECK_EQ(cache.capacity(), std::size_t(0));
}

TEST(rings_of_dependencies_are_refused) {
    {
        Ref<Asset> a = item("a"), b = item("b"), c = item("c");
        a->add_dependency(b);
        b->add_dependency(c);
        CHECK(throws<std::invalid_argument>([&] { c->add_dependency(a); }));
        CHECK(throws<std::invalid_argument>([&] { b->add_dependency(a); }));
        CHECK(throws<std::invalid_argument>([&] { a->add_dependency(a); }));
        CHECK(throws<std::invalid_argument>([&] { a->add_dependency(Ref<Asset>()); }));
        CHECK(c->dependencies().empty());
        CHECK_EQ(b->dependencies().size(), std::size_t(1));
        a->add_dependency(c);
        a->add_dependency(c);
        a->add_dependency(b);
        CHECK_EQ(a->dependencies().size(), std::size_t(2));
        CHECK_EQ(c->use_count(), std::size_t(3));
        CHECK(a->depends_on(c.get()));
        CHECK(!c->depends_on(a.get()));
        CHECK(!a->depends_on(a.get()));
    }
    CHECK_EQ(Asset::live(), 0);
}

TEST(shared_dependencies_are_counted_once) {
    Ref<Asset> root = item("root", 1);
    {
        Ref<Asset> left = item("left", 10), right = item("right", 100), leaf = item("leaf", 1000), deep = item("deep", 10000);
        leaf->add_dependency(deep);
        left->add_dependency(leaf);
        right->add_dependency(leaf);
        right->add_dependency(deep);
        root->add_dependency(left);
        root->add_dependency(right);
        CHECK_EQ(leaf->total_bytes(), std::size_t(11000));
        CHECK_EQ(deep->use_count(), std::size_t(3));
    }
    CHECK_EQ(root->total_bytes(), std::size_t(11111));
    CHECK_EQ(Asset::live(), 5);
    root.reset();
    CHECK_EQ(Asset::live(), 0);
}

TEST(records_and_purge) {
    AssetCache cache(1, counting_loader());
    Ref<Asset> held = cache.load("held");
    cache.load("p");
    cache.load("q");
    CHECK_EQ(cache.tracked(), std::size_t(3));
    CHECK_EQ(cache.alive_count(), std::size_t(2));
    CHECK_EQ(cache.purge(), std::size_t(1));
    CHECK_EQ(cache.purge(), std::size_t(0));
    cache.clear();
    CHECK(cache.alive("held"));
    CHECK(!cache.alive("q"));
    held.reset();
    CHECK_EQ(cache.purge(), std::size_t(2));
    CHECK_EQ(cache.tracked(), std::size_t(0));
    CHECK_EQ(cache.loads(), std::size_t(3));
    cache.load("q");
    CHECK_EQ(cache.loads(), std::size_t(4));
}

TEST(random_cache_use_matches_a_model) {
    std::mt19937 gen(606);
    {
        AssetCache cache(3, counting_loader());
        std::size_t capacity = 3, loads = 0;
        std::vector<std::string> pins;                       // most recent first
        std::map<std::string, std::vector<Ref<Asset>>> held;  // outside owners
        std::map<std::string, bool> tracked;
        auto is_alive = [&](const std::string& n) {
            return std::find(pins.begin(), pins.end(), n) != pins.end() || !held[n].empty();
        };
        for (int step = 0; step < 4000; ++step) {
            const std::string name(1, static_cast<char>('a' + gen() % 9));
            unsigned op = gen() % 10;
            if (op < 5) {
                const bool was_alive = is_alive(name);
                Ref<Asset> got = cache.load(name);
                if (!was_alive) ++loads;
                if (!held[name].empty()) CHECK(got == held[name].front());
                CHECK_EQ(got->name(), name);
                tracked[name] = true;
                pins.erase(std::remove(pins.begin(), pins.end(), name), pins.end());
                if (capacity > 0) pins.insert(pins.begin(), name);
                if (pins.size() > capacity) pins.pop_back();
                if (op < 2) held[name].push_back(got);
            } else if (op < 7) {
                if (!held[name].empty()) held[name].pop_back();
            } else if (op == 7) {
                capacity = gen() % 5;
                cache.set_capacity(capacity);
                if (pins.size() > capacity) pins.resize(capacity);
            } else if (op == 8 && step % 4 == 0) {
                cache.clear();
                pins.clear();
            } else if (op == 9) {
                std::size_t gone = 0;
                for (auto it = tracked.begin(); it != tracked.end();) {
                    if (!is_alive(it->first)) {
                        it = tracked.erase(it);
                        ++gone;
                    } else {
                        ++it;
                    }
                }
                CHECK_EQ(cache.purge(), gone);
            }
            int alive = 0;
            for (char c = 'a'; c < 'a' + 9; ++c) {
                const std::string n(1, c);
                CHECK_EQ(cache.alive(n), is_alive(n));
                alive += is_alive(n);
            }
            CHECK(cache.pinned_names() == pins);
            CHECK_EQ(Asset::live(), alive);
            CHECK_EQ(cache.alive_count(), static_cast<std::size_t>(alive));
            CHECK_EQ(cache.loads(), loads);
            CHECK_EQ(cache.tracked(), tracked.size());
        }
    }
    CHECK_EQ(Asset::live(), 0);
}

TEST_MAIN

