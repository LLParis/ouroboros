#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

#include "executor.hpp"
#include "mini_test.hpp"
#include "ready_queue.hpp"
#include "task_graph.hpp"

static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

TEST(chain_runs_in_order_on_one_thread) {
    TaskGraph g;
    std::vector<int> log;
    g.add_task([&] { log.push_back(0); }, {});
    g.add_task([&] { log.push_back(1); }, {0});
    g.add_task([&] { log.push_back(2); }, {1});
    const RunReport r = run_graph(g, 1);
    CHECK_EQ(log.size(), std::size_t(3));
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK_EQ(log[i], int(i));
        CHECK_EQ(r.order[i], i);
        CHECK(r.state[i] == TaskState::Done);
    }
    CHECK_EQ(r.failed, std::size_t(0));
    CHECK_EQ(r.skipped, std::size_t(0));
}

TEST(task_waits_for_its_slow_dependency) {
    TaskGraph g;
    std::atomic<bool> slow_done{false}, saw_slow_done{false};
    g.add_task([] {}, {});
    g.add_task(
        [&] {
            nap(120);
            slow_done = true;
        },
        {0});
    g.add_task([&] { saw_slow_done = slow_done.load(); }, {0, 1});
    const RunReport r = run_graph(g, 2);
    CHECK(saw_slow_done.load());
    CHECK(r.state[2] == TaskState::Done);
    CHECK_EQ(r.order.size(), std::size_t(3));
    CHECK_EQ(r.order[2], std::size_t(2));
}

TEST(failure_skips_the_dependent_task) {
    TaskGraph g;
    std::atomic<int> ran{0};
    g.add_task([] { throw std::runtime_error("boom"); }, {});
    g.add_task([&] { ++ran; }, {0});
    g.add_task([&] { ran += 10; }, {});
    const RunReport r = run_graph(g, 1);
    CHECK(r.state[0] == TaskState::Failed);
    CHECK(r.state[1] == TaskState::Skipped);
    CHECK(r.state[2] == TaskState::Done);
    CHECK_EQ(ran.load(), 10);
    CHECK_EQ(r.error[0], std::string("boom"));
    CHECK_EQ(r.failed, std::size_t(1));
    CHECK_EQ(r.skipped, std::size_t(1));
}

TEST(independent_tasks_on_four_threads) {
    TaskGraph g;
    std::atomic<int> ran{0};
    for (int i = 0; i < 4; ++i) {
        g.add_task(
            [&] {
                nap(80);
                ++ran;
            },
            {});
    }
    const RunReport r = run_graph(g, 4);
    CHECK_EQ(ran.load(), 4);
    CHECK_EQ(r.order.size(), std::size_t(4));
    std::vector<int> seen(4, 0);
    for (std::size_t id : r.order) ++seen.at(id);
    for (int count : seen) CHECK_EQ(count, 1);
}

TEST(fan_in_runs_after_all_of_its_parents) {
    TaskGraph g;
    std::atomic<int> parents_done{0}, seen_by_child{-1};
    for (int i = 0; i < 3; ++i) {
        g.add_task(
            [&, i] {
                nap(20 * (i + 1));
                ++parents_done;
            },
            {});
    }
    g.add_task([&] { seen_by_child = parents_done.load(); }, {0, 1, 2});
    const RunReport r = run_graph(g, 3);
    CHECK_EQ(seen_by_child.load(), 3);
    CHECK_EQ(r.order.back(), std::size_t(3));
}

TEST(levels_of_a_chain_with_a_side_branch) {
    TaskGraph g;
    g.add_task([] {}, {});
    g.add_task([] {}, {0});
    g.add_task([] {}, {1});
    g.add_task([] {}, {0});
    const std::vector<std::size_t> level = g.levels();
    CHECK_EQ(level[0], std::size_t(0));
    CHECK_EQ(level[1], std::size_t(1));
    CHECK_EQ(level[2], std::size_t(2));
    CHECK_EQ(level[3], std::size_t(1));
}

TEST(dependencies_and_dependents_are_listed) {
    TaskGraph g;
    g.add_task([] {}, {});
    g.add_task([] {}, {0});
    g.add_task([] {}, {1, 0, 1});
    CHECK_EQ(g.size(), std::size_t(3));
    CHECK_EQ(g.deps(2).size(), std::size_t(2));
    CHECK_EQ(g.deps(2)[0], std::size_t(0));
    CHECK_EQ(g.deps(2)[1], std::size_t(1));
    CHECK_EQ(g.dependents(0).size(), std::size_t(2));
    CHECK_EQ(g.dependents(0)[0], std::size_t(1));
    CHECK_EQ(g.dependents(0)[1], std::size_t(2));
    CHECK(g.dependents(2).empty());
}

TEST(ready_queue_hands_out_what_was_pushed) {
    ReadyQueue q;
    q.push(7);
    CHECK_EQ(q.pop().value(), std::size_t(7));
    q.push(3);
    q.close();
    CHECK_EQ(q.pop().value(), std::size_t(3));
    CHECK(!q.pop().has_value());
}

TEST(rejects_bad_arguments) {
    TaskGraph g;
    g.add_task([] {}, {});
    int n = 0;
    try {
        g.add_task([] {}, {1});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        g.add_task(std::function<void()>(), {});
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        run_graph(g, 0);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 3);
    CHECK_EQ(g.size(), std::size_t(1));
}

TEST_MAIN

