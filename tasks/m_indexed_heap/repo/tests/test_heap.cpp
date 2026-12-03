#include <algorithm>
#include <random>
#include <vector>

#include "indexed_heap.hpp"
#include "mini_test.hpp"

TEST(pops_small_set_in_order) {
    IndexedHeap h(5);
    h.push(0, 30);
    h.push(1, 10);
    h.push(2, 20);
    CHECK_EQ(h.pop(), 1);
    CHECK_EQ(h.pop(), 2);
    CHECK_EQ(h.pop(), 0);
    CHECK(!h.contains(0));
}

TEST(equal_priorities_go_by_id) {
    IndexedHeap h(4);
    for (int id : {3, 1, 2, 0}) h.push(id, 7);
    for (int id : {0, 1, 2, 3}) CHECK_EQ(h.pop(), id);
}

TEST(decrease_moves_entry_forward) {
    IndexedHeap h(4);
    h.push(0, 5);
    h.push(1, 6);
    h.push(2, 7);
    h.decrease_key(2, 1);
    CHECK_EQ(h.top(), 2);
    CHECK_EQ(h.priority(2), 1L);
}

TEST(entry_can_be_found_after_a_pop) {
    IndexedHeap h(4);
    h.push(0, 1);
    h.push(1, 3);
    h.push(2, 2);
    CHECK_EQ(h.pop(), 0);
    CHECK(h.erase(2));
    CHECK(!h.contains(2));
    CHECK_EQ(h.top(), 1);
    CHECK_EQ(h.size(), std::size_t(1));
}

TEST(sorts_many_distinct_priorities) {
    std::vector<int> ids(400);
    for (int i = 0; i < 400; ++i) ids[i] = i;
    for (unsigned seed = 1; seed <= 20; ++seed) {
        std::shuffle(ids.begin(), ids.end(), std::mt19937(seed));
        IndexedHeap h(400);
        for (int id : ids) h.push(id, id * 10L);
        for (int i = 0; i < 400; ++i) CHECK_EQ(h.pop(), i);
    }
}

TEST(rejects_bad_push) {
    IndexedHeap h(2);
    h.push(0, 1);
    bool threw = false;
    try {
        h.push(0, 2);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    CHECK_EQ(h.priority(0), 1L);
}

TEST_MAIN

