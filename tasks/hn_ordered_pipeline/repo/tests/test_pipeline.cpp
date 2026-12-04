#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "job_queue.hpp"
#include "mini_test.hpp"
#include "ordered_map.hpp"
#include "reorder_buffer.hpp"
#include "watchdog.hpp"

static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// Collects what the sink saw; only the sink thread writes while the pipeline runs.
struct Record {
    std::mutex mu;
    std::vector<std::size_t> order;
    std::vector<double> values;
    OrderedMap::Sink sink() {
        return [this](std::size_t i, double v) {
            std::lock_guard<std::mutex> lock(mu);
            order.push_back(i);
            values.push_back(v);
        };
    }
};

TEST(reorder_buffer_releases_in_sequence) {
    ReorderBuffer buf(4);
    double v = 0.0;
    buf.put(1, 10.0);
    buf.put(2, 20.0);
    CHECK(!buf.pop_ready(v));
    buf.put(0, 5.0);
    CHECK(buf.pop_ready(v));
    CHECK_EQ(v, 5.0);
    CHECK(buf.pop_ready(v));
    CHECK_EQ(v, 10.0);
    CHECK(buf.pop_ready(v));
    CHECK_EQ(v, 20.0);
    CHECK(!buf.pop_ready(v));
    CHECK_EQ(buf.next(), std::size_t(3));
}

TEST(job_queue_is_first_in_first_out) {
    JobQueue q;
    q.push(Job{0, 1.5});
    q.push(Job{1, 2.5});
    Job job;
    CHECK(q.pop(job));
    CHECK_EQ(job.index, std::size_t(0));
    CHECK(q.pop(job));
    CHECK_EQ(job.input, 2.5);
}

TEST(single_worker_delivers_everything) {
    Watchdog dog("single_worker_delivers_everything");
    Record rec;
    OrderedMap map(1, 16, [](double x) { return 2.0 * x; }, rec.sink());
    for (int i = 0; i < 8; ++i) map.submit(double(i));
    map.finish();
    CHECK_EQ(rec.order.size(), std::size_t(8));
    for (std::size_t i = 0; i < 8; ++i) {
        CHECK_EQ(rec.order[i], i);
        CHECK_EQ(rec.values[i], 2.0 * double(i));
    }
    CHECK_EQ(map.delivered(), std::size_t(8));
}

TEST(nothing_is_lost_when_finish_comes_early) {
    Watchdog dog("nothing_is_lost_when_finish_comes_early");
    Record rec;
    OrderedMap map(2, 16, [](double x) {
        nap(3);
        return x + 0.5;
    }, rec.sink());
    for (int i = 0; i < 10; ++i) map.submit(double(i));
    map.finish();
    CHECK_EQ(rec.order.size(), std::size_t(10));
    CHECK_EQ(map.delivered(), std::size_t(10));
}

TEST(slow_first_item_does_not_reorder_results) {
    Watchdog dog("slow_first_item_does_not_reorder_results");
    Record rec;
    OrderedMap map(2, 16, [](double x) {
        nap(x == 0.0 ? 40 : 2);
        return x * x;
    }, rec.sink());
    for (int i = 0; i < 8; ++i) map.submit(double(i));
    map.finish();
    CHECK_EQ(rec.order.size(), std::size_t(8));
    for (std::size_t i = 0; i < 8; ++i) {
        CHECK_EQ(rec.order[i], i);
        CHECK_EQ(rec.values[i], double(i * i));
    }
}

TEST(delivered_can_be_read_while_running) {
    Watchdog dog("delivered_can_be_read_while_running");
    Record rec;
    std::atomic<bool> stop{false};
    std::size_t last = 0;
    bool monotonic = true;
    {
        OrderedMap map(2, 16, [](double x) {
            nap(2);
            return x;
        }, rec.sink());
        std::thread reader([&] {
            while (!stop.load()) {
                const std::size_t now = map.delivered();
                if (now < last) monotonic = false;
                last = now;
            }
        });
        for (int i = 0; i < 12; ++i) map.submit(double(i));
        map.finish();
        stop = true;
        reader.join();
        CHECK_EQ(map.delivered(), std::size_t(12));
    }
    CHECK(monotonic);
}

TEST(failure_is_rethrown_by_finish) {
    Watchdog dog("failure_is_rethrown_by_finish");
    Record rec;
    OrderedMap map(1, 16, [](double x) {
        if (x == 3.0) throw std::runtime_error("item three");
        return x;
    }, rec.sink());
    for (int i = 0; i < 6; ++i) map.submit(double(i));
    std::string what;
    try {
        map.finish();
    } catch (const std::runtime_error& e) {
        what = e.what();
    }
    CHECK_EQ(what, std::string("item three"));
    CHECK_EQ(rec.order.size(), std::size_t(3));
}

TEST_MAIN
