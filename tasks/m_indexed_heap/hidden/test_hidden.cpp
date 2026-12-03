#include <map>
#include <random>
#include <set>
#include <utility>

#include "indexed_heap.hpp"
#include "mini_test.hpp"

template <typename F>
static bool throws_invalid(F f) {
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

TEST(decrease_key_errors_change_nothing) {
    IndexedHeap h(3);
    h.push(0, 5);
    h.push(1, 6);
    CHECK(throws_invalid([&] { h.decrease_key(0, 9); }));
    CHECK(throws_invalid([&] { h.decrease_key(-1, 1); }));
    CHECK(throws_invalid([&] { h.decrease_key(3, 1); }));
    CHECK(throws_invalid([&] { h.decrease_key(2, 1); }));
    CHECK_EQ(h.pop(), 0);
    CHECK(throws_invalid([&] { h.decrease_key(0, 1); }));
    CHECK_EQ(h.size(), std::size_t(1));
    CHECK_EQ(h.top(), 1);
    h.decrease_key(1, 6);
    CHECK_EQ(h.priority(1), 6L);
}

TEST(empty_heap_errors) {
    IndexedHeap h(1);
    bool threw = false;
    try {
        h.pop();
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(!h.erase(0));
    CHECK(!h.erase(7));
    h.push(0, 1);
    CHECK_EQ(h.pop(), 0);
    h.push(0, 2);
    CHECK_EQ(h.top(), 0);
}

// Erasing here moves the last entry into a different branch, where it is smaller
// than its new parent.
TEST(erase_from_the_middle_keeps_order) {
    IndexedHeap h(10);
    long p[] = {1, 10, 2, 11, 12, 3, 4, 13, 14, 15};
    for (int id = 0; id < 7; ++id) h.push(id, p[id]);
    CHECK(h.erase(3));
    CHECK(h.erase(4));
    long q[] = {1, 2, 3, 4, 10};
    int want[] = {0, 2, 5, 6, 1};
    for (int i = 0; i < 5; ++i) {
        CHECK_EQ(h.priority(h.top()), q[i]);
        CHECK_EQ(h.pop(), want[i]);
    }
    IndexedHeap g(7);
    for (int id = 0; id < 7; ++id) g.push(id, id == 6 ? 2 : (id == 0 ? 0 : (id == 2 ? 1 : id + 10)));
    CHECK(g.erase(4));
    CHECK(g.erase(3));
    CHECK_EQ(g.pop(), 0);
    CHECK_EQ(g.pop(), 2);
    CHECK_EQ(g.pop(), 6);
}

TEST(update_moves_both_ways) {
    IndexedHeap h(5);
    for (int id = 0; id < 5; ++id) h.push(id, id);
    h.update(0, 100);
    CHECK_EQ(h.top(), 1);
    h.update(4, -1);
    CHECK_EQ(h.pop(), 4);
    h.update(1, 1);
    CHECK_EQ(h.pop(), 1);
    CHECK(throws_invalid([&] { h.update(1, 1); }));
}

static void random_run(std::size_t capacity, unsigned seed, int range) {
    std::mt19937 gen(seed);
    IndexedHeap h(capacity);
    std::set<std::pair<long, int>> order;
    std::map<int, long> prio;
    for (int step = 0; step < 20000; ++step) {
        int id = static_cast<int>(gen() % capacity);
        long p = static_cast<long>(gen() % range);
        bool here = prio.count(id) != 0;
        CHECK_EQ(h.contains(id), here);
        switch (gen() % 7) {
            case 0: case 1:
                if (here) {
                    CHECK(throws_invalid([&] { h.push(id, p); }));
                } else {
                    h.push(id, p);
                    prio[id] = p;
                    order.insert({p, id});
                }
                break;
            case 2: {
                if (order.empty()) break;
                auto first = *order.begin();
                CHECK_EQ(h.pop(), first.second);
                order.erase(order.begin());
                prio.erase(first.second);
                break;
            }
            case 3:
                if (!here) {
                    CHECK(throws_invalid([&] { h.decrease_key(id, p); }));
                } else if (p > prio[id]) {
                    CHECK(throws_invalid([&] { h.decrease_key(id, p); }));
                } else {
                    h.decrease_key(id, p);
                    order.erase({prio[id], id});
                    prio[id] = p;
                    order.insert({p, id});
                }
                break;
            case 4:
                if (here) {
                    h.update(id, p);
                    order.erase({prio[id], id});
                    prio[id] = p;
                    order.insert({p, id});
                }
                break;
            case 5:
                CHECK_EQ(h.erase(id), here);
                if (here) {
                    order.erase({prio[id], id});
                    prio.erase(id);
                }
                break;
            default:
                if (!order.empty()) CHECK_EQ(h.top(), order.begin()->second);
                break;
        }
        CHECK_EQ(h.size(), order.size());
    }
}

TEST(matches_ordered_set_under_random_load) {
    random_run(8, 1, 10);
    random_run(32, 2, 40);
    random_run(32, 3, 1000000);
    random_run(200, 4, 500);
}

TEST(drains_in_sorted_order_after_random_load) {
    std::mt19937 gen(9);
    IndexedHeap h(300);
    std::set<std::pair<long, int>> order;
    for (int id = 0; id < 300; ++id) {
        long p = static_cast<long>(gen() % 5000);
        h.push(id, p);
        order.insert({p, id});
    }
    for (int id = 0; id < 300; id += 2) {
        long p = h.priority(id);
        h.erase(id);
        order.erase({p, id});
    }
    for (auto& entry : order) CHECK_EQ(h.pop(), entry.second);
    CHECK_EQ(h.size(), std::size_t(0));
}

TEST_MAIN
