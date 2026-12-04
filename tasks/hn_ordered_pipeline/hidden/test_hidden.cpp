#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "job_queue.hpp"
#include "mini_test.hpp"
#include "ordered_map.hpp"
#include "reorder_buffer.hpp"
#include "watchdog.hpp"

static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

struct Record {
    std::mutex mu;
    std::vector<std::size_t> order;
    std::vector<double> values;
    std::atomic<int> inside{0};
    std::atomic<bool> overlapped{false};
    OrderedMap::Sink sink() {
        return [this](std::size_t i, double v) {
            if (inside.fetch_add(1) != 0) overlapped = true;
            {
                std::lock_guard<std::mutex> lock(mu);
                order.push_back(i);
                values.push_back(v);
            }
            inside.fetch_sub(1);
        };
    }
    std::size_t count() {
        std::lock_guard<std::mutex> lock(mu);
        return order.size();
    }
};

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

TEST(reorder_buffer_window_slides_forever) {
    ReorderBuffer buf(3);
    double v = 0.0;
    for (std::size_t seq = 0; seq < 50; ++seq) {
        CHECK(buf.accepts(seq));
        buf.put(seq, double(seq) * 1.5);
        CHECK_EQ(buf.stored(), std::size_t(1));
        CHECK(buf.pop_ready(v));
        CHECK_EQ(v, double(seq) * 1.5);
        CHECK_EQ(buf.stored(), std::size_t(0));
    }
    buf.put(52, 1.0);
    buf.put(51, 2.0);
    CHECK(!buf.pop_ready(v));
    buf.put(50, 3.0);
    CHECK(buf.pop_ready(v) && v == 3.0);
    buf.put(53, 4.0);
    CHECK(buf.pop_ready(v) && v == 2.0);
    CHECK(buf.pop_ready(v) && v == 1.0);
    CHECK(buf.pop_ready(v) && v == 4.0);
    CHECK_EQ(buf.next(), std::size_t(54));
}

TEST(reorder_buffer_rejects_bad_sequence_numbers) {
    ReorderBuffer buf(2);
    double v = 0.0;
    CHECK(!buf.accepts(2));
    int n = 0;
    n += throws<std::out_of_range>([&] { buf.put(2, 1.0); });
    buf.put(1, 1.0);
    n += throws<std::logic_error>([&] { buf.put(1, 1.0); });
    buf.put(0, 0.5);
    CHECK(buf.pop_ready(v));
    CHECK(!buf.accepts(0));
    n += throws<std::out_of_range>([&] { buf.put(0, 9.0); });
    CHECK(buf.accepts(2));
    n += throws<std::invalid_argument>([] { ReorderBuffer none(0); });
    CHECK_EQ(n, 4);
}

TEST(job_queue_keeps_jobs_pushed_before_close) {
    JobQueue q;
    for (std::size_t i = 0; i < 5; ++i) q.push(Job{i, double(i)});
    q.close();
    Job job;
    for (std::size_t i = 0; i < 5; ++i) {
        CHECK(q.pop(job));
        CHECK_EQ(job.index, i);
    }
    CHECK(!q.pop(job));
    CHECK(!q.pop(job));
    CHECK_EQ(throws<std::logic_error>([&] { q.push(Job{9, 0.0}); }), 1);
}

TEST(job_queue_close_releases_every_waiting_thread) {
    Watchdog dog("job_queue_close_releases_every_waiting_thread");
    JobQueue q;
    std::atomic<int> waiting{0}, released{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 4; ++i) {
        pool.emplace_back([&] {
            Job job;
            ++waiting;
            if (!q.pop(job)) ++released;
        });
    }
    while (waiting.load() < 4) std::this_thread::yield();
    nap(30);
    q.close();
    for (std::thread& t : pool) t.join();
    CHECK_EQ(released.load(), 4);
}

TEST(many_items_arrive_in_order_through_a_small_window) {
    Watchdog dog("many_items_arrive_in_order_through_a_small_window");
    Record rec;
    OrderedMap map(4, 5, [](double x) {
        const int i = int(x);
        if (i % 7 == 0) nap(1);
        return x * 0.5 + 1.0;
    }, rec.sink());
    for (int i = 0; i < 1500; ++i) map.submit(double(i));
    map.finish();
    CHECK_EQ(rec.order.size(), std::size_t(1500));
    for (std::size_t i = 0; i < 1500; ++i) {
        CHECK_EQ(rec.order[i], i);
        CHECK_EQ(rec.values[i], double(i) * 0.5 + 1.0);
    }
    CHECK(!rec.overlapped.load());
    CHECK_EQ(map.delivered(), std::size_t(1500));
}

TEST(window_limits_the_open_items) {
    Watchdog dog("window_limits_the_open_items");
    Record rec;
    std::atomic<bool> gate{false};
    OrderedMap map(3, 3, [&](double x) {
        if (x == 0.0) {
            while (!gate.load()) std::this_thread::yield();
        }
        return x;
    }, rec.sink());
    for (int i = 0; i < 3; ++i) map.submit(double(i));
    std::atomic<bool> fourth_in{false};
    std::thread producer([&] {
        map.submit(3.0);
        fourth_in = true;
    });
    nap(150);
    const bool admitted_early = fourth_in.load();
    const std::size_t seen_early = rec.count();
    gate = true;
    producer.join();
    CHECK(!admitted_early);
    CHECK_EQ(seen_early, std::size_t(0));
    CHECK(fourth_in.load());
    map.finish();
    CHECK_EQ(rec.order.size(), std::size_t(4));
    for (std::size_t i = 0; i < 4; ++i) CHECK_EQ(rec.order[i], i);
}

TEST(lowest_failing_index_wins) {
    Watchdog dog("lowest_failing_index_wins");
    Record rec;
    std::atomic<bool> later_failed{false};
    OrderedMap map(3, 8, [&](double x) -> double {
        if (x == 1.0) {
            while (!later_failed.load()) std::this_thread::yield();
            nap(20);
            throw std::runtime_error("item one");
        }
        if (x == 2.0) {
            later_failed = true;
            throw std::runtime_error("item two");
        }
        return x;
    }, rec.sink());
    for (int i = 0; i < 5; ++i) map.submit(double(i));
    std::string what;
    try {
        map.finish();
    } catch (const std::runtime_error& e) {
        what = e.what();
    }
    CHECK_EQ(what, std::string("item one"));
    CHECK_EQ(rec.order.size(), std::size_t(1));
    CHECK_EQ(rec.order[0], std::size_t(0));
    CHECK_EQ(throws<std::runtime_error>([&] { map.finish(); }), 1);
}

TEST(delivery_stops_exactly_at_the_failure) {
    Watchdog dog("delivery_stops_exactly_at_the_failure");
    Record rec;
    OrderedMap map(4, 32, [](double x) -> double {
        if (x == 5.0) {
            nap(20);
            throw std::domain_error("item five");
        }
        return x + 100.0;
    }, rec.sink());
    for (int i = 0; i < 20; ++i) map.submit(double(i));
    CHECK_EQ(throws<std::domain_error>([&] { map.finish(); }), 1);
    CHECK_EQ(rec.order.size(), std::size_t(5));
    for (std::size_t i = 0; i < 5; ++i) {
        CHECK_EQ(rec.order[i], i);
        CHECK_EQ(rec.values[i], double(i) + 100.0);
    }
    CHECK_EQ(map.delivered(), std::size_t(5));
}

TEST(submit_does_not_block_after_a_failure) {
    Watchdog dog("submit_does_not_block_after_a_failure");
    Record rec;
    OrderedMap map(2, 2, [](double x) -> double {
        if (x == 0.0) throw std::runtime_error("first item");
        return x;
    }, rec.sink());
    for (int i = 0; i < 40; ++i) map.submit(double(i));
    CHECK_EQ(throws<std::runtime_error>([&] { map.finish(); }), 1);
    CHECK_EQ(rec.order.size(), std::size_t(0));
}

TEST(destructor_is_quiet_without_finish) {
    Watchdog dog("destructor_is_quiet_without_finish");
    Record rec;
    {
        OrderedMap map(3, 8, [](double x) {
            nap(1);
            return x;
        }, rec.sink());
        for (int i = 0; i < 20; ++i) map.submit(double(i));
    }
    CHECK_EQ(rec.order.size(), std::size_t(20));
    Record other;
    {
        OrderedMap map(2, 8, [](double x) -> double {
            if (x == 1.0) throw std::runtime_error("ignored");
            return x;
        }, other.sink());
        for (int i = 0; i < 4; ++i) map.submit(double(i));
    }
    CHECK_EQ(other.order.size(), std::size_t(1));
}

TEST(idle_workers_stop_at_finish) {
    Watchdog dog("idle_workers_stop_at_finish");
    Record rec;
    {
        OrderedMap map(6, 4, [](double x) { return x; }, rec.sink());
        nap(50);
        map.finish();
    }
    {
        OrderedMap map(6, 4, [](double x) { return x; }, rec.sink());
        for (int i = 0; i < 3; ++i) map.submit(double(i));
        while (map.delivered() < 3) std::this_thread::yield();
        nap(50);
        map.finish();
        map.finish();
    }
    CHECK_EQ(rec.order.size(), std::size_t(3));
}

TEST(argument_and_state_checks) {
    Watchdog dog("argument_and_state_checks");
    Record rec;
    int n = 0;
    n += throws<std::invalid_argument>([&] { OrderedMap map(0, 4, [](double x) { return x; }, rec.sink()); });
    n += throws<std::invalid_argument>([&] { OrderedMap map(2, 0, [](double x) { return x; }, rec.sink()); });
    OrderedMap map(1, 1, [](double x) { return -x; }, rec.sink());
    for (int i = 0; i < 6; ++i) map.submit(double(i));
    map.finish();
    n += throws<std::logic_error>([&] { map.submit(1.0); });
    CHECK_EQ(n, 3);
    CHECK_EQ(rec.order.size(), std::size_t(6));
    CHECK_EQ(rec.values[5], -5.0);
}

TEST_MAIN
