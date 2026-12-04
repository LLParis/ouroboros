#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "lease.hpp"
#include "mini_test.hpp"
#include "resource_pool.hpp"

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

static long elapsed_ms(Clock::time_point since) {
    return static_cast<long>(std::chrono::duration_cast<milliseconds>(Clock::now() - since).count());
}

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

TEST(smallest_free_id_is_handed_out) {
    ResourcePool pool(5);
    for (std::size_t want = 0; want < 5; ++want) CHECK_EQ(pool.acquire().value(), want);
    pool.release(1);
    pool.release(3);
    pool.release(2);
    CHECK_EQ(pool.acquire().value(), std::size_t(1));
    CHECK_EQ(pool.try_acquire().value(), std::size_t(2));
    pool.release(0);
    pool.release(4);
    CHECK_EQ(pool.acquire_for(milliseconds(10)).value(), std::size_t(0));
    CHECK_EQ(pool.acquire().value(), std::size_t(3));
    CHECK_EQ(pool.acquire().value(), std::size_t(4));
    CHECK(!pool.try_acquire().has_value());
    for (std::size_t id = 5; id-- > 0;) pool.release(id);
    CHECK_EQ(pool.acquire().value(), std::size_t(0));
}

TEST(release_of_a_resource_that_is_not_acquired) {
    ResourcePool pool(3);
    int n = 0;
    n += throws<std::invalid_argument>([&] { pool.release(0); });
    n += throws<std::invalid_argument>([&] { pool.release(3); });
    n += throws<std::invalid_argument>([&] { pool.release(1000000); });
    const std::size_t a = pool.acquire().value();
    pool.release(a);
    n += throws<std::invalid_argument>([&] { pool.release(a); });
    n += throws<std::invalid_argument>([&] { pool.release(2); });
    CHECK_EQ(n, 5);
    // The rejected calls changed nothing: three distinct resources remain.
    CHECK_EQ(pool.available(), std::size_t(3));
    CHECK_EQ(pool.acquire().value(), std::size_t(0));
    CHECK_EQ(pool.acquire().value(), std::size_t(1));
    CHECK_EQ(pool.acquire().value(), std::size_t(2));
    CHECK(!pool.try_acquire().has_value());
    CHECK_EQ(pool.in_use(), std::size_t(3));
}

TEST(close_wakes_every_waiting_thread) {
    ResourcePool pool(1);
    const std::size_t held = pool.acquire().value();
    std::atomic<int> empty_results{0};
    std::vector<std::thread> waiters;
    const Clock::time_point start = Clock::now();
    for (int t = 0; t < 4; ++t) {
        waiters.emplace_back([&] {
            if (!pool.acquire_for(milliseconds(4000)).has_value()) ++empty_results;
        });
    }
    std::this_thread::sleep_for(milliseconds(100));
    pool.close();
    for (std::thread& w : waiters) w.join();
    CHECK_EQ(empty_results.load(), 4);
    CHECK(elapsed_ms(start) < 2000);
    CHECK_EQ(pool.stats().timeouts, std::uint64_t(0));
    pool.release(held);
    pool.close();
    CHECK(pool.closed());
}

TEST(close_also_ends_plain_acquire) {
    ResourcePool pool(1);
    const std::size_t held = pool.acquire().value();
    std::atomic<int> state{0};
    std::thread waiter([&] {
        state = 1;
        const std::optional<std::size_t> got = pool.acquire_for(milliseconds(3000));
        state = got.has_value() ? 3 : 2;
    });
    std::this_thread::sleep_for(milliseconds(80));
    CHECK_EQ(state.load(), 1);
    pool.close();
    waiter.join();
    CHECK_EQ(state.load(), 2);
    pool.release(held);
    CHECK_EQ(pool.available(), std::size_t(1));
    CHECK(!pool.acquire().has_value());
    CHECK(!pool.try_acquire().has_value());
    CHECK_EQ(pool.stats().acquired, std::uint64_t(1));
}

TEST(timeouts_on_several_threads_are_all_counted) {
    ResourcePool pool(1);
    const std::size_t held = pool.acquire().value();
    std::vector<std::thread> waiters;
    for (int t = 0; t < 4; ++t) {
        waiters.emplace_back([&] {
            if (pool.acquire_for(milliseconds(60)).has_value()) throw std::runtime_error("unexpected resource");
        });
    }
    for (std::thread& w : waiters) w.join();
    CHECK_EQ(pool.stats().timeouts, std::uint64_t(4));
    CHECK_EQ(pool.stats().acquired, std::uint64_t(1));
    pool.release(held);
}

TEST(acquire_for_returns_as_soon_as_a_resource_is_free) {
    ResourcePool pool(1);
    const std::size_t held = pool.acquire().value();
    std::thread releaser([&] {
        std::this_thread::sleep_for(milliseconds(70));
        pool.release(held);
    });
    const Clock::time_point start = Clock::now();
    const std::optional<std::size_t> got = pool.acquire_for(milliseconds(3000));
    const long waited = elapsed_ms(start);
    releaser.join();
    CHECK(got.has_value());
    CHECK(waited >= 50);
    CHECK(waited < 1500);
    CHECK_EQ(pool.stats().timeouts, std::uint64_t(0));
    const Clock::time_point again = Clock::now();
    CHECK(!pool.acquire_for(milliseconds(120)).has_value());
    CHECK(elapsed_ms(again) >= 120);
    CHECK(!pool.acquire_for(milliseconds(0)).has_value());
    CHECK_EQ(pool.stats().timeouts, std::uint64_t(2));
    pool.release(*got);
}

TEST(blocked_acquirers_each_get_a_released_resource) {
    ResourcePool pool(2);
    const std::size_t a = pool.acquire().value(), b = pool.acquire().value();
    std::atomic<int> got{0};
    std::vector<std::thread> waiters;
    for (int t = 0; t < 2; ++t) {
        waiters.emplace_back([&] {
            const std::optional<std::size_t> id = pool.acquire();
            if (id.has_value()) ++got;
        });
    }
    std::this_thread::sleep_for(milliseconds(60));
    CHECK_EQ(got.load(), 0);
    pool.release(a);
    pool.release(b);
    for (std::thread& w : waiters) w.join();
    CHECK_EQ(got.load(), 2);
    CHECK_EQ(pool.in_use(), std::size_t(2));
    CHECK_EQ(pool.stats().acquired, std::uint64_t(4));
    CHECK_EQ(pool.stats().peak_in_use, std::size_t(2));
}

TEST(with_resource_releases_when_the_callback_throws) {
    ResourcePool pool(2);
    CHECK_EQ(throws<std::runtime_error>([&] { with_resource(pool, [](std::size_t) { throw std::runtime_error("job failed"); }); }), 1);
    CHECK_EQ(pool.in_use(), std::size_t(0));
    CHECK_EQ(throws<std::logic_error>([&] { with_resource(pool, [](std::size_t) { throw std::logic_error("again"); }); }), 1);
    CHECK_EQ(pool.available(), std::size_t(2));
    std::size_t seen = 9;
    CHECK(with_resource(pool, [&](std::size_t id) { seen = id; }));
    CHECK_EQ(seen, std::size_t(0));
    CHECK_EQ(pool.stats().acquired, std::uint64_t(3));
}

TEST(moving_a_lease_transfers_the_resource) {
    ResourcePool pool(3);
    Lease a = acquire_lease(pool);
    Lease b = std::move(a);
    CHECK(!a.holds());
    CHECK(b.holds());
    CHECK_EQ(b.id(), std::size_t(0));
    CHECK_EQ(pool.in_use(), std::size_t(1));
    Lease c;
    c = std::move(b);
    CHECK(!b.holds());
    CHECK_EQ(c.id(), std::size_t(0));
    CHECK_EQ(pool.in_use(), std::size_t(1));
    CHECK_EQ(throws<std::logic_error>([&] { (void)a.id(); }), 1);
    {
        std::vector<Lease> many;
        many.push_back(acquire_lease(pool));
        many.push_back(acquire_lease(pool));
        CHECK_EQ(pool.in_use(), std::size_t(3));
    }
    CHECK_EQ(pool.in_use(), std::size_t(1));
}

TEST(assigning_to_a_lease_releases_what_it_held) {
    ResourcePool pool(3);
    Lease first = acquire_lease(pool);   // 0
    Lease second = acquire_lease(pool);  // 1
    first = std::move(second);
    CHECK(first.holds());
    CHECK(!second.holds());
    CHECK_EQ(first.id(), std::size_t(1));
    CHECK_EQ(pool.in_use(), std::size_t(1));
    CHECK_EQ(pool.try_acquire().value(), std::size_t(0));
    pool.release(0);
    Lease& alias = first;
    first = std::move(alias);
    CHECK(first.holds());
    CHECK_EQ(first.id(), std::size_t(1));
    first = Lease();
    CHECK(!first.holds());
    CHECK_EQ(pool.in_use(), std::size_t(0));
    pool.close();
    CHECK(!acquire_lease(pool).holds());
}

TEST(resources_are_never_shared) {
    const std::size_t capacity = 3;
    ResourcePool pool(capacity);
    std::vector<std::atomic<int>> owners(capacity);
    for (auto& o : owners) o = 0;
    std::atomic<int> clashes{0};
    std::atomic<std::uint64_t> total{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < 6; ++t) {
        workers.emplace_back([&, t] {
            for (int i = 0; i < 400; ++i) {
                std::optional<std::size_t> id;
                if ((i + t) % 3 == 0) {
                    id = pool.try_acquire();
                } else if ((i + t) % 3 == 1) {
                    id = pool.acquire_for(milliseconds(2000));
                } else {
                    id = pool.acquire();
                }
                if (!id.has_value()) continue;
                if (++owners[*id] != 1) ++clashes;
                ++total;
                if (i % 50 == 0) std::this_thread::yield();
                --owners[*id];
                pool.release(*id);
            }
        });
    }
    for (std::thread& w : workers) w.join();
    CHECK_EQ(clashes.load(), 0);
    CHECK_EQ(pool.in_use(), std::size_t(0));
    CHECK_EQ(pool.available(), capacity);
    const ResourcePool::Stats s = pool.stats();
    CHECK_EQ(s.acquired, total.load());
    CHECK(s.peak_in_use >= 1 && s.peak_in_use <= capacity);
    CHECK_EQ(s.timeouts, std::uint64_t(0));
}

TEST(leases_from_many_threads) {
    ResourcePool pool(2);
    std::atomic<int> inside{0}, too_many{0}, runs{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&] {
            for (int i = 0; i < 200; ++i) {
                with_resource(pool, [&](std::size_t) {
                    if (++inside > 2) ++too_many;
                    ++runs;
                    --inside;
                });
            }
        });
    }
    for (std::thread& w : workers) w.join();
    CHECK_EQ(too_many.load(), 0);
    CHECK_EQ(runs.load(), 800);
    CHECK_EQ(pool.in_use(), std::size_t(0));
    CHECK_EQ(pool.stats().acquired, std::uint64_t(800));
}

TEST(statistics_and_bad_arguments) {
    ResourcePool pool(4);
    const std::size_t a = pool.acquire().value();
    const std::size_t b = pool.try_acquire().value();
    const std::size_t c = pool.acquire_for(milliseconds(5)).value();
    pool.release(b);
    const std::size_t d = pool.acquire().value();
    CHECK_EQ(d, std::size_t(1));
    ResourcePool::Stats s = pool.stats();
    CHECK_EQ(s.acquired, std::uint64_t(4));
    CHECK_EQ(s.peak_in_use, std::size_t(3));
    CHECK_EQ(s.timeouts, std::uint64_t(0));
    CHECK(!pool.closed());
    pool.release(a);
    pool.release(c);
    pool.release(d);
    CHECK_EQ(pool.stats().peak_in_use, std::size_t(3));
    CHECK_EQ(throws<std::invalid_argument>([] { ResourcePool bad(0); }), 1);
}

TEST_MAIN

