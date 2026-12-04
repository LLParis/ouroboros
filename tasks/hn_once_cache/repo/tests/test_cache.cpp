#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

#include "flight.hpp"
#include "lru_index.hpp"
#include "mini_test.hpp"
#include "once_cache.hpp"
#include "stall_guard.hpp"

static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

TEST(lru_index_orders_keys_by_use) {
    LruIndex lru;
    lru.touch(1);
    lru.touch(2);
    lru.touch(3);
    CHECK_EQ(lru.oldest(), 1);
    lru.touch(1);
    CHECK_EQ(lru.oldest(), 2);
    CHECK(lru.order() == std::vector<int>({2, 3, 1}));
    CHECK(lru.erase(2));
    CHECK_EQ(lru.oldest(), 3);
    CHECK_EQ(lru.size(), std::size_t(2));
}

TEST(flight_hands_over_its_value) {
    Flight f;
    f.fulfil(2.5);
    CHECK_EQ(f.wait(), 2.5);
    CHECK_EQ(f.wait(), 2.5);
}

TEST(values_are_computed_once) {
    std::atomic<int> calls{0};
    OnceCache cache(4, [&](int key) {
        ++calls;
        return key * 1.5;
    });
    CHECK_EQ(cache.get(2), 3.0);
    CHECK_EQ(cache.get(2), 3.0);
    CHECK_EQ(cache.get(4), 6.0);
    CHECK_EQ(calls.load(), 2);
    const CacheStats s = cache.stats();
    CHECK_EQ(s.hits, std::size_t(1));
    CHECK_EQ(s.misses, std::size_t(2));
    CHECK_EQ(cache.size(), std::size_t(2));
}

TEST(least_recently_used_value_is_dropped) {
    OnceCache cache(2, [](int key) { return double(key); });
    cache.get(1);
    cache.get(2);
    cache.get(1);
    cache.get(3);
    CHECK(cache.contains(1));
    CHECK(!cache.contains(2));
    CHECK(cache.contains(3));
    CHECK_EQ(cache.stats().evictions, std::size_t(1));
}

TEST(different_keys_compute_at_the_same_time) {
    StallGuard guard("different_keys_compute_at_the_same_time");
    std::atomic<bool> first_inside{false}, second_inside{false};
    OnceCache cache(4, [&](int key) {
        if (key == 1) {
            first_inside = true;
            while (!second_inside.load()) std::this_thread::yield();
        } else {
            second_inside = true;
        }
        return double(key);
    });
    std::thread a([&] { cache.get(1); });
    while (!first_inside.load()) std::this_thread::yield();
    std::thread b([&] { cache.get(2); });
    a.join();
    b.join();
    CHECK_EQ(cache.size(), std::size_t(2));
}

TEST(two_threads_share_one_computation) {
    StallGuard guard("two_threads_share_one_computation");
    std::atomic<int> calls{0};
    OnceCache cache(4, [&](int key) {
        ++calls;
        nap(40);
        return key + 0.25;
    });
    double got[2] = {0.0, 0.0};
    std::thread a([&] { got[0] = cache.get(7); });
    std::thread b([&] { got[1] = cache.get(7); });
    a.join();
    b.join();
    CHECK_EQ(calls.load(), 1);
    CHECK_EQ(got[0], 7.25);
    CHECK_EQ(got[1], 7.25);
}

TEST(stats_can_be_read_while_running) {
    StallGuard guard("stats_can_be_read_while_running");
    OnceCache cache(8, [](int key) { return double(key); });
    std::atomic<bool> stop{false};
    std::size_t seen = 0;
    std::thread reader([&] {
        while (!stop.load()) seen = cache.stats().hits + cache.stats().misses;
    });
    for (int round = 0; round < 200; ++round) cache.get(round % 5);
    stop = true;
    reader.join();
    CHECK(seen <= 200);
    CHECK_EQ(cache.stats().misses, std::size_t(5));
}

TEST(a_failure_reaches_the_caller) {
    OnceCache cache(2, [](int key) -> double {
        if (key < 0) throw std::domain_error("negative key");
        return double(key);
    });
    int threw = 0;
    try {
        cache.get(-1);
    } catch (const std::domain_error&) {
        ++threw;
    }
    CHECK_EQ(threw, 1);
    CHECK_EQ(cache.get(3), 3.0);
}

TEST_MAIN
