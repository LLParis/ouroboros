#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

#include "flight.hpp"
#include "lru_index.hpp"
#include "mini_test.hpp"
#include "once_cache.hpp"
#include "stall_guard.hpp"

static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(lru_erase_works_anywhere_in_the_order) {
    LruIndex lru;
    for (int k : {5, 6, 7, 8}) lru.touch(k);
    CHECK(lru.erase(6));
    CHECK(lru.order() == std::vector<int>({5, 7, 8}));
    CHECK(!lru.contains(6));
    CHECK(lru.contains(5));
    CHECK(lru.erase(8));
    CHECK(lru.order() == std::vector<int>({5, 7}));
    CHECK(!lru.erase(8));
    CHECK(!lru.erase(99));
    CHECK_EQ(lru.size(), std::size_t(2));
    lru.touch(6);
    CHECK(lru.order() == std::vector<int>({5, 7, 6}));
    CHECK_EQ(lru.oldest(), 5);
}

TEST(lru_touch_and_empty_index) {
    LruIndex lru;
    CHECK_EQ(throws<std::logic_error>([&] { lru.oldest(); }), 1);
    CHECK(lru.order().empty());
    lru.touch(4);
    lru.touch(4);
    lru.touch(9);
    lru.touch(4);
    CHECK_EQ(lru.size(), std::size_t(2));
    CHECK(lru.order() == std::vector<int>({9, 4}));
    CHECK(lru.erase(9));
    CHECK(lru.erase(4));
    CHECK_EQ(throws<std::logic_error>([&] { lru.oldest(); }), 1);
}

TEST(flight_releases_every_waiter) {
    StallGuard guard("flight_releases_every_waiter");
    Flight f;
    std::atomic<int> waiting{0};
    std::atomic<int> sum{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 6; ++i) {
        pool.emplace_back([&] {
            ++waiting;
            sum += int(f.wait());
        });
    }
    while (waiting.load() < 6) std::this_thread::yield();
    nap(40);
    f.fulfil(3.0);
    for (std::thread& t : pool) t.join();
    CHECK_EQ(sum.load(), 18);
    CHECK_EQ(f.wait(), 3.0);
}

TEST(flight_failure_and_double_completion) {
    StallGuard guard("flight_failure_and_double_completion");
    Flight f;
    std::atomic<int> caught{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 3; ++i) {
        pool.emplace_back([&] { caught += throws<std::out_of_range>([&] { f.wait(); }); });
    }
    nap(20);
    f.fail(std::make_exception_ptr(std::out_of_range("nope")));
    for (std::thread& t : pool) t.join();
    CHECK_EQ(caught.load(), 3);
    CHECK_EQ(throws<std::out_of_range>([&] { f.wait(); }), 1);
    CHECK_EQ(throws<std::logic_error>([&] { f.fulfil(1.0); }), 1);
    CHECK_EQ(throws<std::logic_error>([&] { f.fail(std::make_exception_ptr(std::runtime_error("x"))); }), 1);
    Flight g;
    g.fulfil(4.0);
    CHECK_EQ(throws<std::logic_error>([&] { g.fulfil(5.0); }), 1);
    CHECK_EQ(g.wait(), 4.0);
}

TEST(many_threads_share_one_computation) {
    StallGuard guard("many_threads_share_one_computation");
    std::atomic<int> calls{0};
    OnceCache cache(4, [&](int key) {
        ++calls;
        nap(60);
        return key * 0.5;
    });
    std::atomic<int> right{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 8; ++i) {
        pool.emplace_back([&] {
            if (cache.get(9) == 4.5) ++right;
        });
    }
    for (std::thread& t : pool) t.join();
    CHECK_EQ(calls.load(), 1);
    CHECK_EQ(right.load(), 8);
    const CacheStats s = cache.stats();
    CHECK_EQ(s.misses, std::size_t(1));
    CHECK_EQ(s.hits, std::size_t(7));
}

TEST(a_failure_reaches_every_waiter) {
    StallGuard guard("a_failure_reaches_every_waiter");
    std::atomic<int> calls{0};
    OnceCache cache(4, [&](int key) -> double {
        ++calls;
        nap(80);
        throw std::runtime_error(key == 1 ? "one" : "other");
    });
    std::atomic<int> caught{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 5; ++i) {
        pool.emplace_back([&] { caught += throws<std::runtime_error>([&] { cache.get(1); }); });
    }
    for (std::thread& t : pool) t.join();
    CHECK_EQ(caught.load(), 5);
    CHECK_EQ(calls.load(), 1);
    CHECK_EQ(cache.size(), std::size_t(0));
    CHECK_EQ(cache.stats().hits, std::size_t(0));
}

TEST(a_failure_is_not_cached) {
    StallGuard guard("a_failure_is_not_cached");
    std::atomic<int> calls{0};
    OnceCache cache(4, [&](int key) -> double {
        if (++calls == 1) throw std::runtime_error("first try");
        return key * 2.0;
    });
    CHECK_EQ(throws<std::runtime_error>([&] { cache.get(6); }), 1);
    CHECK(!cache.contains(6));
    CHECK_EQ(cache.get(6), 12.0);
    CHECK_EQ(cache.get(6), 12.0);
    CHECK_EQ(calls.load(), 2);
    const CacheStats s = cache.stats();
    CHECK_EQ(s.misses, std::size_t(2));
    CHECK_EQ(s.hits, std::size_t(1));
}

TEST(invalidate_drops_only_that_key) {
    StallGuard guard("invalidate_drops_only_that_key");
    std::atomic<int> calls{0};
    OnceCache cache(3, [&](int key) {
        ++calls;
        return double(key);
    });
    for (int k : {1, 2, 3}) cache.get(k);
    CHECK(cache.invalidate(2));
    CHECK(!cache.invalidate(2));
    CHECK(!cache.invalidate(42));
    CHECK_EQ(cache.size(), std::size_t(2));
    cache.get(4);
    CHECK(cache.contains(1) && cache.contains(3) && cache.contains(4));
    CHECK_EQ(cache.stats().evictions, std::size_t(0));
    cache.get(5);
    CHECK(!cache.contains(1));
    CHECK(cache.contains(3) && cache.contains(4) && cache.contains(5));
    CHECK_EQ(cache.stats().evictions, std::size_t(1));
    cache.get(2);
    CHECK_EQ(calls.load(), 6);
    CHECK(!cache.contains(3));
}

TEST(contains_and_size_do_not_count_as_use) {
    OnceCache cache(2, [](int key) { return double(key); });
    cache.get(1);
    cache.get(2);
    CHECK(cache.contains(1));
    CHECK_EQ(cache.size(), std::size_t(2));
    cache.get(3);
    CHECK(!cache.contains(1));
    CHECK(cache.contains(2));
    cache.get(2);
    cache.get(4);
    CHECK(cache.contains(2));
    CHECK(!cache.contains(3));
}

TEST(capacity_one_and_eviction_counts) {
    std::atomic<int> calls{0};
    OnceCache cache(1, [&](int key) {
        ++calls;
        return double(key);
    });
    for (int round = 0; round < 3; ++round) {
        for (int k : {1, 1, 2, 2}) CHECK_EQ(cache.get(k), double(k));
    }
    CHECK_EQ(calls.load(), 6);
    const CacheStats s = cache.stats();
    CHECK_EQ(s.misses, std::size_t(6));
    CHECK_EQ(s.hits, std::size_t(6));
    CHECK_EQ(s.evictions, std::size_t(5));
    CHECK_EQ(cache.size(), std::size_t(1));
}

TEST(mixed_load_keeps_every_guarantee) {
    StallGuard guard("mixed_load_keeps_every_guarantee");
    std::atomic<int> calls{0}, wrong{0};
    OnceCache cache(8, [&](int key) {
        ++calls;
        if (key % 5 == 0) std::this_thread::yield();
        return key * 1.5 + 1.0;
    });
    std::vector<std::thread> pool;
    for (int t = 0; t < 6; ++t) {
        pool.emplace_back([&, t] {
            for (int i = 0; i < 400; ++i) {
                const int key = (i * (t + 3) + t) % 20;
                if (cache.get(key) != key * 1.5 + 1.0) ++wrong;
                if (cache.size() > 8) ++wrong;
            }
        });
    }
    for (std::thread& th : pool) th.join();
    CHECK_EQ(wrong.load(), 0);
    const CacheStats s = cache.stats();
    CHECK_EQ(s.hits + s.misses, std::size_t(2400));
    CHECK_EQ(s.misses, std::size_t(calls.load()));
    CHECK(cache.size() <= 8);
    CHECK_EQ(s.misses - s.evictions, cache.size());
}

TEST(rejects_bad_arguments) {
    int n = 0;
    n += throws<std::invalid_argument>([] { OnceCache cache(0, [](int k) { return double(k); }); });
    n += throws<std::invalid_argument>([] { OnceCache cache(3, OnceCache::Compute()); });
    CHECK_EQ(n, 2);
}

TEST_MAIN
