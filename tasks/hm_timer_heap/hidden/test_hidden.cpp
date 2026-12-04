#include <algorithm>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "handle_heap.hpp"
#include "mini_test.hpp"
#include "timer_queue.hpp"

using Ints = std::vector<int>;

struct Keyed {
    int key;
    int tag;
};
struct ByKey {
    bool operator()(const Keyed& a, const Keyed& b) const { return a.key < b.key; }
};

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

TEST(handles_follow_their_elements_through_the_heap) {
    HandleHeap<int> heap;
    std::vector<std::pair<Handle, int>> all;
    for (int v : {50, 20, 80, 10, 90, 30, 70, 60, 40, 15, 25, 5}) all.push_back({heap.push(v), v});
    for (const auto& entry : all) CHECK_EQ(*heap.get(entry.first), entry.second);
    CHECK_EQ(heap.pop(), 5);
    CHECK_EQ(heap.pop(), 10);
    for (const auto& entry : all) {
        if (entry.second > 10) CHECK_EQ(*heap.get(entry.first), entry.second);
        else CHECK(heap.get(entry.first) == nullptr);
    }
    CHECK(heap.top_handle() == all[9].first);
    CHECK(heap.erase(all[4].first));
    CHECK(heap.erase(all[1].first));
    CHECK(heap.update(all[2].first, 1));
    Ints rest;
    while (!heap.empty()) rest.push_back(heap.pop());
    CHECK(rest == (Ints{1, 15, 25, 30, 40, 50, 60, 70}));
}

TEST(order_is_restored_after_an_erase_in_either_direction) {
    HandleHeap<int> heap;
    std::vector<Handle> h;
    for (int v : {1, 10, 2, 11, 12, 3, 4}) h.push_back(heap.push(v));
    CHECK(heap.erase(h[3]));
    CHECK(heap.erase(h[4]));
    Ints out;
    while (!heap.empty()) out.push_back(heap.pop());
    CHECK(out == (Ints{1, 2, 3, 4, 10}));
    HandleHeap<int> second;
    h.clear();
    for (int v : {1, 50, 2, 60, 70, 3, 4}) h.push_back(second.push(v));
    CHECK(second.update(h[6], 55));
    CHECK(second.update(h[3], 0));
    CHECK(second.update(h[0], 65));
    out.clear();
    while (!second.empty()) out.push_back(second.pop());
    CHECK(out == (Ints{0, 2, 3, 50, 55, 65, 70}));
}

TEST(equal_elements_leave_in_the_order_they_entered) {
    HandleHeap<Keyed, ByKey> heap;
    std::vector<Handle> h;
    for (int tag = 0; tag < 30; ++tag) h.push_back(heap.push(Keyed{tag % 3, tag}));
    CHECK(heap.update(h[0], Keyed{0, 100}));
    CHECK(heap.erase(h[4]));
    Ints tags;
    while (!heap.empty()) tags.push_back(heap.pop().tag);
    Ints want;
    for (int key = 0; key < 3; ++key) {
        for (int tag = 0; tag < 30; ++tag) {
            if (tag % 3 == key && tag != 0 && tag != 4) want.push_back(tag);
        }
        if (key == 0) want.push_back(100);
    }
    CHECK(tags == want);
}

struct Touchy {
    static inline bool armed = false;
    int v = 0;
    Touchy() = default;
    explicit Touchy(int x) : v(x) {}
    Touchy(const Touchy& o) : v(o.v) {
        if (armed) throw std::runtime_error("touchy copy");
    }
    Touchy& operator=(const Touchy&) = default;
    friend bool operator<(const Touchy& a, const Touchy& b) { return a.v < b.v; }
};

TEST(a_failed_push_changes_nothing) {
    HandleHeap<Touchy> heap;
    Handle a = heap.push(Touchy(3));
    heap.push(Touchy(1));
    const Touchy extra(0);
    Touchy::armed = true;
    CHECK(throws<std::runtime_error>([&] { heap.push(extra); }));
    Touchy::armed = false;
    CHECK_EQ(heap.size(), std::size_t(2));
    CHECK_EQ(heap.live_slots(), std::size_t(2));
    CHECK_EQ(heap.slot_count(), std::size_t(2));
    CHECK_EQ(heap.top().v, 1);
    CHECK_EQ(heap.get(a)->v, 3);
    heap.push(extra);
    CHECK_EQ(heap.slot_count(), std::size_t(3));
    CHECK_EQ(heap.top().v, 0);
}

TEST(a_handle_never_comes_back) {
    HandleHeap<int> heap;
    std::vector<Handle> dead;
    for (int round = 0; round < 50; ++round) {
        Handle a = heap.push(round), b = heap.push(round + 1000);
        for (const Handle& old : dead) {
            CHECK(!heap.contains(old));
            CHECK(!(old == a) && !(old == b));
        }
        CHECK(heap.erase(b));
        CHECK_EQ(heap.pop(), round);
        CHECK(!heap.erase(a));
        CHECK(!heap.update(b, 1));
        CHECK(heap.get(a) == nullptr);
        dead.push_back(a);
        dead.push_back(b);
    }
    CHECK_EQ(heap.slot_count(), std::size_t(2));
    CHECK(!heap.contains(Handle{7, 1}));
    CHECK(!heap.contains(Handle{0xFFFFFFFFu, 1}));
    CHECK_EQ(heap.live_slots(), std::size_t(0));
}

TEST(clear_ends_every_handle_for_good) {
    HandleHeap<int> heap;
    std::vector<Handle> old;
    for (int i = 0; i < 6; ++i) old.push_back(heap.push(i));
    heap.clear();
    CHECK_EQ(heap.size(), std::size_t(0));
    CHECK_EQ(heap.live_slots(), std::size_t(0));
    std::vector<Handle> fresh;
    for (int i = 10; i < 16; ++i) fresh.push_back(heap.push(i));
    CHECK_EQ(heap.slot_count(), std::size_t(6));
    for (const Handle& h : old) {
        CHECK(!heap.contains(h));
        CHECK(!heap.erase(h));
        for (const Handle& f : fresh) CHECK(!(f == h));
    }
    CHECK_EQ(heap.size(), std::size_t(6));
    for (int i = 0; i < 6; ++i) CHECK_EQ(*heap.get(fresh[i]), 10 + i);
}

TEST(a_moved_from_heap_is_empty_and_usable) {
    HandleHeap<int> a;
    Handle h = a.push(5);
    a.push(9);
    HandleHeap<int> b(std::move(a));
    CHECK_EQ(a.size(), std::size_t(0));
    CHECK(!a.contains(h));
    CHECK(throws<std::out_of_range>([&] { a.top(); }));
    CHECK_EQ(*b.get(h), 5);
    a.push(1);
    a.push(0);
    CHECK_EQ(a.pop(), 0);
    CHECK_EQ(a.live_slots(), std::size_t(1));
    a = std::move(b);
    CHECK_EQ(b.size(), std::size_t(0));
    CHECK_EQ(a.top(), 5);
    CHECK(a.erase(h));
    CHECK_EQ(a.pop(), 9);
    CHECK(throws<std::out_of_range>([&] { b.top_handle(); }));
}

TEST(callbacks_can_reshape_the_queue_while_it_runs) {
    TimerQueue q;
    Ints log;
    TimerQueue::Id victim = q.schedule(20, [&log](TimerQueue&) { log.push_back(-1); });
    q.schedule(10, [&log, &victim](TimerQueue& self) {
        for (int i = 0; i < 64; ++i) self.schedule(30 + i, [&log, i](TimerQueue&) { log.push_back(30 + i); });
        self.schedule(5, [&log](TimerQueue&) { log.push_back(5); });
        self.cancel(victim);
        log.push_back(10);
    });
    CHECK_EQ(q.run_until(40), std::size_t(13));
    Ints want{10, 5};
    for (int t = 30; t <= 40; ++t) want.push_back(t);
    CHECK(log == want);
    CHECK_EQ(q.pending(), std::size_t(53));
    CHECK(!q.cancel(victim));
}

TEST(a_repeating_timer_can_cancel_itself) {
    TimerQueue q;
    std::vector<std::string> log;
    TimerQueue::Id id;
    const std::string label = "a label that is far too long to sit inside a small string";
    int runs = 0;
    id = q.schedule_every(10, 10, [&, label](TimerQueue& self) {
        if (++runs == 3) {
            CHECK(self.cancel(id));
            for (int i = 0; i < 20; ++i) self.schedule(1000 + i, [](TimerQueue&) {});
        }
        log.push_back(label);
    });
    CHECK_EQ(q.run_until(100), std::size_t(3));
    CHECK(log == (std::vector<std::string>(3, label)));
    CHECK(!q.cancel(id));
    CHECK(!q.reschedule(id, 5));
    CHECK_EQ(q.pending(), std::size_t(20));
    TimerQueue::Id slow = q.schedule_every(200, 50, [&](TimerQueue&) { ++runs; });
    CHECK(q.reschedule(slow, 120));
    CHECK_EQ(q.run_until(230), std::size_t(3));
    CHECK_EQ(runs, 6);
}

TEST(the_clock_only_moves_forward) {
    TimerQueue q;
    int fired = 0;
    q.schedule(50, [&](TimerQueue&) { ++fired; });
    q.run_until(40);
    CHECK(throws<std::invalid_argument>([&] { q.run_until(39); }));
    CHECK_EQ(q.now(), 40L);
    CHECK_EQ(q.run_until(40), std::size_t(0));
    q.schedule(10, [&](TimerQueue&) { fired += 10; });
    CHECK_EQ(q.run_until(40), std::size_t(1));
    CHECK_EQ(fired, 10);
    CHECK(throws<std::invalid_argument>([&] { q.schedule(60, TimerQueue::Callback()); }));
    CHECK(throws<std::invalid_argument>([&] { q.schedule_every(60, 0, [](TimerQueue&) {}); }));
    CHECK(throws<std::invalid_argument>([&] { q.schedule_every(60, 5, TimerQueue::Callback()); }));
    CHECK_EQ(q.pending(), std::size_t(1));
    long due = 0;
    CHECK(q.next_due(due));
    CHECK_EQ(due, 50L);
}

TEST(timers_due_together_fire_in_the_order_they_got_that_time) {
    TimerQueue q;
    Ints log;
    std::vector<TimerQueue::Id> ids;
    for (int i = 0; i < 12; ++i) ids.push_back(q.schedule(100, [&log, i](TimerQueue&) { log.push_back(i); }));
    TimerQueue::Id early = q.schedule(7, [&log](TimerQueue&) { log.push_back(77); });
    CHECK(q.reschedule(ids[2], 100));
    CHECK(q.reschedule(early, 100));
    CHECK(q.cancel(ids[5]));
    q.schedule_every(50, 50, [&log](TimerQueue&) { log.push_back(50); });
    CHECK_EQ(q.run_until(100), std::size_t(14));
    CHECK(log == (Ints{50, 0, 1, 3, 4, 6, 7, 8, 9, 10, 11, 2, 77, 50}));
}

TEST(random_heap_traffic_matches_a_model) {
    std::mt19937 gen(7001);
    HandleHeap<Keyed, ByKey> heap;
    struct Item {
        Handle h;
        int key;
        long entered;
        bool alive;
    };
    std::vector<Item> items;
    long clock = 0;
    for (int step = 0; step < 5000; ++step) {
        unsigned op = gen() % 10;
        if (op < 4) {
            const int key = static_cast<int>(gen() % 20);
            items.push_back({heap.push(Keyed{key, static_cast<int>(items.size())}), key, clock++, true});
        } else if (op < 6 && !items.empty()) {
            Item& it = items[gen() % items.size()];
            CHECK_EQ(heap.erase(it.h), it.alive);
            it.alive = false;
        } else if (op < 8 && !items.empty()) {
            const std::size_t at = gen() % items.size();
            const int key = static_cast<int>(gen() % 20);
            CHECK_EQ(heap.update(items[at].h, Keyed{key, static_cast<int>(at)}), items[at].alive);
            if (items[at].alive) {
                items[at].key = key;
                items[at].entered = clock++;
            }
        } else if (op == 8 && step % 500 == 499) {
            heap.clear();
            for (Item& it : items) it.alive = false;
        } else {
            const Item* best = nullptr;
            for (const Item& it : items) {
                if (!it.alive) continue;
                if (!best || it.key < best->key || (it.key == best->key && it.entered < best->entered)) best = &it;
            }
            if (best == nullptr) {
                CHECK(heap.empty());
            } else {
                CHECK(heap.top_handle() == best->h);
                CHECK_EQ(heap.pop().tag, static_cast<int>(best - items.data()));
                items[static_cast<std::size_t>(best - items.data())].alive = false;
            }
        }
        std::size_t alive = 0;
        for (const Item& it : items) alive += it.alive;
        CHECK_EQ(heap.size(), alive);
        CHECK_EQ(heap.live_slots(), alive);
        if (!items.empty()) {
            const Item& probe = items[gen() % items.size()];
            CHECK_EQ(heap.contains(probe.h), probe.alive);
            if (probe.alive) CHECK_EQ(heap.get(probe.h)->key, probe.key);
        }
    }
}

TEST_MAIN

