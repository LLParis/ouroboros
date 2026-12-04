#include <atomic>
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <thread>

#include "executor.hpp"
#include "mini_test.hpp"
#include "ready_queue.hpp"
#include "task_graph.hpp"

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

TEST(skips_reach_every_indirect_dependent) {
    TaskGraph g;
    std::atomic<int> ran{0};
    g.add_task([] { throw std::runtime_error("root failed"); }, {});  // 0
    g.add_task([&] { ran += 1; }, {0});                                // 1
    g.add_task([&] { ran += 10; }, {1});                               // 2
    g.add_task([&] { ran += 100; }, {2});                              // 3
    g.add_task([&] { ran += 1000; }, {});                              // 4
    g.add_task([&] { ran += 10000; }, {4, 2});                         // 5
    g.add_task([&] { ran += 100000; }, {4});                           // 6
    for (std::size_t threads : {1u, 3u}) {
        ran = 0;
        const RunReport r = run_graph(g, threads);
        CHECK(r.state[0] == TaskState::Failed);
        for (std::size_t id : {1u, 2u, 3u, 5u}) CHECK(r.state[id] == TaskState::Skipped);
        CHECK(r.state[4] == TaskState::Done);
        CHECK(r.state[6] == TaskState::Done);
        CHECK_EQ(ran.load(), 101000);
        CHECK_EQ(r.failed, std::size_t(1));
        CHECK_EQ(r.skipped, std::size_t(4));
        CHECK_EQ(r.order.size(), std::size_t(3));
        for (std::size_t id = 1; id < 7; ++id) CHECK(r.error[id].empty());
    }
}

TEST(one_thread_runs_the_smallest_ready_id_first) {
    TaskGraph g;
    std::vector<std::size_t> log;
    for (std::size_t id = 0; id < 5; ++id) g.add_task([&log, id] { log.push_back(id); }, {});
    g.add_task([&log] { log.push_back(5); }, {3});
    g.add_task([&log] { log.push_back(6); }, {0, 4});
    const RunReport r = run_graph(g, 1);
    CHECK_EQ(log.size(), std::size_t(7));
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK_EQ(log[i], i);
        CHECK_EQ(r.order[i], i);
    }
    // A failure in the middle leaves the order of the rest unchanged.
    TaskGraph h;
    std::vector<std::size_t> ran;
    h.add_task([&ran] { ran.push_back(0); }, {});
    h.add_task([] { throw std::runtime_error("x"); }, {});
    h.add_task([&ran] { ran.push_back(2); }, {});
    h.add_task([&ran] { ran.push_back(3); }, {1});
    h.add_task([&ran] { ran.push_back(4); }, {0});
    const RunReport s = run_graph(h, 1);
    CHECK_EQ(ran.size(), std::size_t(3));
    CHECK_EQ(ran[0], std::size_t(0));
    CHECK_EQ(ran[1], std::size_t(2));
    CHECK_EQ(ran[2], std::size_t(4));
    const std::size_t want[4] = {0, 1, 2, 4};
    CHECK_EQ(s.order.size(), std::size_t(4));
    for (std::size_t i = 0; i < 4; ++i) CHECK_EQ(s.order[i], want[i]);
}

TEST(ready_queue_pops_the_smallest_id) {
    ReadyQueue q;
    for (std::size_t id : {5u, 1u, 9u, 3u, 7u}) q.push(id);
    CHECK_EQ(q.pop().value(), std::size_t(1));
    CHECK_EQ(q.pop().value(), std::size_t(3));
    q.push(0);
    q.push(4);
    CHECK_EQ(q.pop().value(), std::size_t(0));
    CHECK_EQ(q.pop().value(), std::size_t(4));
    q.close();
    q.close();
    CHECK_EQ(q.pop().value(), std::size_t(5));
    CHECK_EQ(q.pop().value(), std::size_t(7));
    CHECK_EQ(q.pop().value(), std::size_t(9));
    CHECK(!q.pop().has_value());
    CHECK(!q.pop().has_value());
    CHECK_EQ(throws<std::logic_error>([&] { q.push(1); }), 1);
}

TEST(ready_queue_wakes_blocked_threads) {
    ReadyQueue q;
    std::atomic<int> got{0}, ended{0};
    std::vector<std::thread> waiters;
    for (int t = 0; t < 3; ++t) {
        waiters.emplace_back([&] {
            for (;;) {
                const std::optional<std::size_t> id = q.pop();
                if (!id.has_value()) break;
                got += int(*id);
            }
            ++ended;
        });
    }
    nap(30);
    CHECK_EQ(ended.load(), 0);
    for (std::size_t id = 1; id <= 10; ++id) q.push(id);
    nap(30);
    q.close();
    for (std::thread& w : waiters) w.join();
    CHECK_EQ(got.load(), 55);
    CHECK_EQ(ended.load(), 3);
}

TEST(anything_thrown_is_a_failure) {
    TaskGraph g;
    std::atomic<int> ran{0};
    g.add_task([] { throw 42; }, {});
    g.add_task([] { throw std::string("text"); }, {});
    g.add_task([] { throw std::out_of_range("far away"); }, {});
    g.add_task([&] { ++ran; }, {0});
    g.add_task([&] { ++ran; }, {1, 2});
    g.add_task([&] { ran += 10; }, {});
    for (std::size_t threads : {1u, 2u}) {
        ran = 0;
        const RunReport r = run_graph(g, threads);
        CHECK(r.state[0] == TaskState::Failed);
        CHECK(r.state[1] == TaskState::Failed);
        CHECK(r.state[2] == TaskState::Failed);
        CHECK_EQ(r.error[0], std::string("unknown error"));
        CHECK_EQ(r.error[1], std::string("unknown error"));
        CHECK_EQ(r.error[2], std::string("far away"));
        CHECK(r.state[3] == TaskState::Skipped);
        CHECK(r.state[4] == TaskState::Skipped);
        CHECK(r.state[5] == TaskState::Done);
        CHECK_EQ(ran.load(), 10);
        CHECK_EQ(r.failed, std::size_t(3));
        CHECK_EQ(r.skipped, std::size_t(2));
        CHECK_EQ(r.order.size(), std::size_t(4));
    }
}

TEST(failures_at_the_same_moment_are_all_counted) {
    for (std::size_t threads : {2u, 4u}) {
        TaskGraph g;
        for (int i = 0; i < 4; ++i) {
            g.add_task(
                [] {
                    nap(70);
                    throw std::runtime_error("late");
                },
                {});
        }
        for (std::size_t i = 0; i < 4; ++i) g.add_task([] {}, {i});
        const RunReport r = run_graph(g, threads);
        CHECK_EQ(r.failed, std::size_t(4));
        CHECK_EQ(r.skipped, std::size_t(4));
        CHECK_EQ(r.order.size(), std::size_t(4));
        for (std::size_t i = 0; i < 4; ++i) {
            CHECK(r.state[i] == TaskState::Failed);
            CHECK_EQ(r.error[i], std::string("late"));
            CHECK(r.state[4 + i] == TaskState::Skipped);
        }
    }
}

// Tracks how many tasks are inside their body at once.
struct Gauge {
    std::atomic<int> inside{0}, peak{0}, runs{0};
    void enter() {
        const int now = ++inside;
        int seen = peak.load();
        while (now > seen && !peak.compare_exchange_weak(seen, now)) {
        }
        ++runs;
    }
    void leave() { --inside; }
};

TEST(ready_tasks_really_run_at_the_same_time) {
    TaskGraph g;
    Gauge gauge;
    for (int i = 0; i < 4; ++i) {
        g.add_task(
            [&gauge] {
                gauge.enter();
                nap(150);
                gauge.leave();
            },
            {});
    }
    const auto start = std::chrono::steady_clock::now();
    const RunReport r = run_graph(g, 4);
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    CHECK_EQ(gauge.runs.load(), 4);
    CHECK(gauge.peak.load() >= 3);
    CHECK(took.count() < 450);
    CHECK_EQ(r.order.size(), std::size_t(4));
}

TEST(never_more_tasks_at_once_than_threads) {
    TaskGraph g;
    Gauge gauge;
    for (int i = 0; i < 10; ++i) {
        g.add_task(
            [&gauge] {
                gauge.enter();
                nap(15);
                gauge.leave();
            },
            {});
    }
    const RunReport r = run_graph(g, 2);
    CHECK_EQ(gauge.runs.load(), 10);
    CHECK(gauge.peak.load() <= 2);
    CHECK(gauge.peak.load() == 2);
    CHECK_EQ(r.order.size(), std::size_t(10));
    Gauge single;
    TaskGraph h;
    for (int i = 0; i < 5; ++i) {
        h.add_task(
            [&single] {
                single.enter();
                nap(5);
                single.leave();
            },
            {});
    }
    run_graph(h, 1);
    CHECK_EQ(single.peak.load(), 1);
}

TEST(levels_follow_the_longest_chain) {
    TaskGraph g;
    g.add_task([] {}, {});         // 0: level 0
    g.add_task([] {}, {0});        // 1: 1
    g.add_task([] {}, {1});        // 2: 2
    g.add_task([] {}, {0, 2});     // 3: 3
    g.add_task([] {}, {});         // 4: 0
    g.add_task([] {}, {4, 3});     // 5: 4
    g.add_task([] {}, {0, 4});     // 6: 1
    g.add_task([] {}, {6, 5, 1});  // 7: 5
    const std::size_t want[8] = {0, 1, 2, 3, 0, 4, 1, 5};
    const std::vector<std::size_t> level = g.levels();
    CHECK_EQ(level.size(), std::size_t(8));
    for (std::size_t i = 0; i < 8; ++i) CHECK_EQ(level[i], want[i]);
    CHECK(TaskGraph().levels().empty());
}

TEST(random_graph_respects_every_dependency) {
    const std::size_t n = 60;
    for (std::size_t threads : {1u, 4u}) {
        TaskGraph g;
        std::vector<std::atomic<int>> done(n);
        for (auto& d : done) d = 0;
        std::atomic<int> violations{0};
        std::uint64_t s = 2024;
        for (std::size_t id = 0; id < n; ++id) {
            std::vector<std::size_t> deps;
            for (int k = 0; k < 3 && id > 0; ++k) {
                s = s * 6364136223846793005ULL + 1442695040888963407ULL;
                if ((s >> 40) % 3 != 0) deps.push_back(static_cast<std::size_t>((s >> 33) % id));
            }
            g.add_task(
                [&g, &done, &violations, id] {
                    for (std::size_t dep : g.deps(id)) {
                        if (done[dep].load() != 1) ++violations;
                    }
                    if (id % 7 == 0) nap(2);
                    ++done[id];
                },
                deps);
        }
        const RunReport r = run_graph(g, threads);
        CHECK_EQ(violations.load(), 0);
        CHECK_EQ(r.order.size(), n);
        std::vector<std::size_t> position(n, n);
        for (std::size_t i = 0; i < n; ++i) position.at(r.order[i]) = i;
        for (std::size_t id = 0; id < n; ++id) {
            CHECK_EQ(done[id].load(), 1);
            CHECK(r.state[id] == TaskState::Done);
            CHECK(position[id] < n);
            for (std::size_t dep : g.deps(id)) CHECK(position[dep] < position[id]);
        }
    }
}

TEST(many_tasks_finish_at_once_without_losing_any) {
    TaskGraph g;
    std::atomic<int> ran{0};
    for (int i = 0; i < 6; ++i) {
        g.add_task(
            [&ran] {
                nap(60);
                ++ran;
            },
            {});
    }
    g.add_task([&ran] { ++ran; }, {0, 1, 2, 3, 4, 5, 5, 0});
    const RunReport r = run_graph(g, 6);
    CHECK_EQ(ran.load(), 7);
    CHECK_EQ(r.order.size(), std::size_t(7));
    CHECK_EQ(r.order.back(), std::size_t(6));
    std::vector<int> seen(7, 0);
    for (std::size_t id : r.order) ++seen.at(id);
    for (int count : seen) CHECK_EQ(count, 1);
    CHECK_EQ(g.deps(6).size(), std::size_t(6));
}

TEST(more_threads_than_tasks_and_empty_graphs) {
    TaskGraph empty;
    const RunReport none = run_graph(empty, 3);
    CHECK(none.state.empty());
    CHECK(none.order.empty());
    CHECK(none.error.empty());
    CHECK_EQ(none.failed, std::size_t(0));
    TaskGraph g;
    std::atomic<int> ran{0};
    g.add_task([&ran] { ++ran; }, {});
    g.add_task([&ran] { ++ran; }, {0});
    const RunReport r = run_graph(g, 8);
    CHECK_EQ(ran.load(), 2);
    CHECK_EQ(r.order.size(), std::size_t(2));
    CHECK_EQ(r.order[0], std::size_t(0));
    // The same graph can be run again.
    const RunReport again = run_graph(g, 2);
    CHECK_EQ(ran.load(), 4);
    CHECK(again.state[1] == TaskState::Done);
}

TEST(rejects_bad_arguments) {
    TaskGraph g;
    g.add_task([] {}, {});
    g.add_task([] {}, {0});
    int n = 0;
    n += throws<std::invalid_argument>([&] { g.add_task([] {}, {2}); });
    n += throws<std::invalid_argument>([&] { g.add_task([] {}, {0, 7}); });
    n += throws<std::invalid_argument>([&] { g.add_task(std::function<void()>(), {0}); });
    n += throws<std::invalid_argument>([&] { run_graph(g, 0); });
    n += throws<std::invalid_argument>([] { run_graph(TaskGraph(), 0); });
    n += throws<std::out_of_range>([&] { g.deps(2); });
    n += throws<std::out_of_range>([&] { g.dependents(5); });
    n += throws<std::out_of_range>([&] { g.run_task(2); });
    CHECK_EQ(n, 8);
    CHECK_EQ(g.size(), std::size_t(2));
    CHECK(g.dependents(1).empty());
}

TEST_MAIN

