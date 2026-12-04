#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

#include "lease.hpp"
#include "mini_test.hpp"
#include "resource_pool.hpp"

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

static long elapsed_ms(Clock::time_point since) {
    return static_cast<long>(std::chrono::duration_cast<milliseconds>(Clock::now() - since).count());
}

TEST(acquire_until_empty_then_reuse) {
    ResourcePool pool(2);
    CHECK_EQ(pool.capacity(), std::size_t(2));
    CHECK_EQ(pool.acquire().value(), std::size_t(0));
    CHECK_EQ(pool.acquire().value(), std::size_t(1));
    CHECK(!pool.try_acquire().has_value());
    pool.release(1);
    CHECK_EQ(pool.try_acquire().value(), std::size_t(1));
    pool.release(0);
    pool.release(1);
}

TEST(counts_follow_acquire_and_release) {
    ResourcePool pool(3);
    CHECK_EQ(pool.available(), std::size_t(3));
    const std::size_t a = pool.acquire().value();
    const std::size_t b = pool.acquire().value();
    CHECK_EQ(pool.in_use(), std::size_t(2));
    CHECK_EQ(pool.available(), std::size_t(1));
    pool.release(a);
    CHECK_EQ(pool.in_use(), std::size_t(1));
    CHECK_EQ(pool.available(), std::size_t(2));
    pool.release(b);
    CHECK_EQ(pool.in_use(), std::size_t(0));
    CHECK_EQ(pool.stats().acquired, std::uint64_t(2));
    CHECK_EQ(pool.stats().peak_in_use, std::size_t(2));
}

TEST(acquire_waits_for_a_release) {
    ResourcePool pool(1);
    const std::size_t held = pool.acquire().value();
    std::thread releaser([&] {
        std::this_thread::sleep_for(milliseconds(80));
        pool.release(held);
    });
    const Clock::time_point start = Clock::now();
    const std::optional<std::size_t> got = pool.acquire();
    const long waited = elapsed_ms(start);
    releaser.join();
    CHECK(got.has_value());
    CHECK_EQ(got.value(), std::size_t(0));
    CHECK(waited >= 50);
    pool.release(0);
}

TEST(acquire_for_gives_up_after_the_timeout) {
    ResourcePool pool(1);
    const std::size_t held = pool.acquire().value();
    const Clock::time_point start = Clock::now();
    CHECK(!pool.acquire_for(milliseconds(60)).has_value());
    CHECK(elapsed_ms(start) >= 60);
    CHECK_EQ(pool.stats().timeouts, std::uint64_t(1));
    pool.release(held);
    CHECK_EQ(pool.acquire_for(milliseconds(60)).value(), std::size_t(0));
    pool.release(0);
}

TEST(two_threads_try_to_acquire) {
    ResourcePool pool(1);
    std::atomic<bool> go{false};
    std::atomic<int> holders{0}, clashes{0}, wins{0};
    auto work = [&] {
        while (!go.load()) std::this_thread::yield();
        for (int i = 0; i < 3000; ++i) {
            const std::optional<std::size_t> id = pool.try_acquire();
            if (!id.has_value()) continue;
            if (++holders != 1) ++clashes;
            ++wins;
            --holders;
            pool.release(*id);
        }
    };
    std::thread a(work), b(work);
    go.store(true);
    a.join();
    b.join();
    CHECK_EQ(clashes.load(), 0);
    CHECK(wins.load() > 0);
    CHECK_EQ(pool.in_use(), std::size_t(0));
}

TEST(closed_pool_refuses_acquisitions) {
    ResourcePool pool(2);
    const std::size_t held = pool.acquire().value();
    pool.close();
    CHECK(pool.closed());
    CHECK(!pool.acquire().has_value());
    CHECK(!pool.try_acquire().has_value());
    CHECK(!pool.acquire_for(milliseconds(20)).has_value());
    pool.release(held);
    CHECK_EQ(pool.in_use(), std::size_t(0));
}

TEST(lease_releases_at_scope_exit) {
    ResourcePool pool(1);
    {
        Lease lease = acquire_lease(pool);
        CHECK(lease.holds());
        CHECK_EQ(lease.id(), std::size_t(0));
        CHECK_EQ(pool.in_use(), std::size_t(1));
    }
    CHECK_EQ(pool.in_use(), std::size_t(0));
    Lease again = acquire_lease(pool);
    again.reset();
    again.reset();
    CHECK(!again.holds());
    CHECK_EQ(pool.in_use(), std::size_t(0));
}

TEST(with_resource_runs_the_callback) {
    ResourcePool pool(2);
    std::size_t seen = 99;
    CHECK(with_resource(pool, [&](std::size_t id) {
        seen = id;
        CHECK_EQ(pool.in_use(), std::size_t(1));
    }));
    CHECK_EQ(seen, std::size_t(0));
    CHECK_EQ(pool.in_use(), std::size_t(0));
    pool.close();
    CHECK(!with_resource(pool, [&](std::size_t) { seen = 5; }));
    CHECK_EQ(seen, std::size_t(0));
}

TEST(rejects_bad_arguments) {
    int n = 0;
    try {
        ResourcePool pool(0);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        ResourcePool pool(2);
        pool.release(2);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        Lease empty;
        (void)empty.id();
    } catch (const std::logic_error&) {
        ++n;
    }
    CHECK_EQ(n, 3);
}

TEST_MAIN

