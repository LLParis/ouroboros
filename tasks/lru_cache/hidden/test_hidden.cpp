#include <algorithm>
#include <random>
#include <vector>

#include "lru.hpp"
#include "mini_test.hpp"

TEST(zero_capacity_stores_nothing) {
    LruCache c(0);
    c.put(1, 10);
    int v = 0;
    CHECK(!c.get(1, v));
    CHECK_EQ(c.size(), std::size_t(0));
}

TEST(overwrite_moves_to_front) {
    LruCache c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 5);
    CHECK_EQ(c.keys_by_recency()[0], 1);
    CHECK_EQ(c.size(), std::size_t(2));
}

TEST(overwrite_never_grows) {
    LruCache c(2);
    for (int i = 0; i < 100; ++i) c.put(7, i);
    CHECK_EQ(c.size(), std::size_t(1));
}

TEST(capacity_one) {
    LruCache c(1);
    c.put(1, 1);
    c.put(2, 2);
    int v = 0;
    CHECK(!c.get(1, v));
    CHECK(c.get(2, v));
    CHECK_EQ(v, 2);
}

TEST(recency_order_after_gets) {
    LruCache c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    int v = 0;
    c.get(1, v);
    c.get(2, v);
    std::vector<int> expect{2, 1, 3};
    CHECK(c.keys_by_recency() == expect);
}

TEST(matches_reference_under_random_load) {
    std::mt19937 gen(42);
    std::uniform_int_distribution<int> key(0, 15), op(0, 1);
    LruCache c(5);
    std::vector<std::pair<int, int>> model;
    for (int i = 0; i < 5000; ++i) {
        int k = key(gen);
        auto it = std::find_if(model.begin(), model.end(), [&](auto& p) { return p.first == k; });
        if (op(gen) == 0) {
            int v = -1;
            bool hit = c.get(k, v);
            CHECK_EQ(hit, it != model.end());
            if (hit) {
                CHECK_EQ(v, it->second);
                auto copy = *it;
                model.erase(it);
                model.insert(model.begin(), copy);
            }
        } else {
            c.put(k, i);
            if (it != model.end()) model.erase(it);
            model.insert(model.begin(), {k, i});
            if (model.size() > 5) model.pop_back();
        }
        CHECK_EQ(c.size(), model.size());
    }
}

TEST_MAIN
