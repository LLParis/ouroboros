#include <atomic>
#include <chrono>
#include <cstdlib>
#include <stdexcept>

#include "mini_test.hpp"
#include "pool.hpp"

struct Deadline {
    std::mutex mu;
    std::condition_variable cv;
    bool done = false;
    std::thread watcher;
    explicit Deadline(const char* name)
        : watcher([this, name] {
              std::unique_lock<std::mutex> lock(mu);
              if (!cv.wait_for(lock, std::chrono::seconds(10), [this] { return done; })) {
                  std::printf("FAIL %s: still blocked after 10 s\n", name);
                  std::fflush(stdout);
                  std::_Exit(1);
              }
          }) {}
    ~Deadline() {
        {
            std::lock_guard<std::mutex> lock(mu);
            done = true;
        }
        cv.notify_all();
        watcher.join();
    }
};

struct Gate {
    std::mutex mu;
    std::condition_variable cv;
    bool open = false;
    void wait() {
        std::unique_lock<std::mutex> lock(mu);
        cv.wait(lock, [this] { return open; });
    }
    void release() {
        {
            std::lock_guard<std::mutex> lock(mu);
            open = true;
        }
        cv.notify_all();
    }
};

TEST(many_rounds_of_wait_idle) {
    Deadline d("many_rounds_of_wait_idle");
    std::atomic<int> count{0};
    ThreadPool pool(4);
    for (int round = 1; round <= 60; ++round) {
        for (int i = 0; i < 40; ++i) pool.submit([&] { ++count; });
        pool.wait_idle();
        CHECK_EQ(count.load(), round * 40);
        CHECK_EQ(pool.pending(), std::size_t(0));
    }
}

TEST(pending_counts_queued_and_running) {
    Deadline d("pending_counts_queued_and_running");
    Gate gate, started;
    ThreadPool pool(1);
    pool.submit([&] {
        started.release();
        gate.wait();
    });
    started.wait();
    for (int i = 0; i < 5; ++i) pool.submit([] {});
    CHECK_EQ(pool.pending(), std::size_t(6));
    std::thread opener([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        gate.release();
    });
    pool.wait_idle();
    CHECK_EQ(pool.pending(), std::size_t(0));
    opener.join();
}

TEST(tasks_submitting_tasks) {
    Deadline d("tasks_submitting_tasks");
    std::atomic<int> count{0};
    ThreadPool pool(3);
    for (int i = 0; i < 20; ++i) {
        pool.submit([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            pool.submit([&] { ++count; });
        });
    }
    pool.wait_idle();
    CHECK_EQ(count.load(), 20);
}

TEST(shutdown_drains_every_worker) {
    Deadline d("shutdown_drains_every_worker");
    std::atomic<int> count{0};
    Gate gate;
    ThreadPool pool(3);
    for (int i = 0; i < 3; ++i) {
        pool.submit([&] {
            gate.wait();
            ++count;
        });
    }
    for (int i = 0; i < 300; ++i) pool.submit([&] { ++count; });
    std::thread opener([&] {
        while (!pool.stopping()) std::this_thread::yield();
        gate.release();
    });
    pool.shutdown();
    opener.join();
    CHECK_EQ(count.load(), 303);
}

TEST(concurrent_shutdown_calls) {
    Deadline d("concurrent_shutdown_calls");
    for (int round = 0; round < 5; ++round) {
        std::atomic<int> count{0}, ready{0};
        std::atomic<bool> go{false};
        ThreadPool pool(4);
        for (int i = 0; i < 200; ++i) pool.submit([&] { ++count; });
        std::vector<std::thread> callers;
        std::atomic<int> early{0};
        for (int c = 0; c < 4; ++c) {
            callers.emplace_back([&] {
                ++ready;
                while (!go) std::this_thread::yield();
                pool.shutdown();
                if (count.load() != 200) ++early;
            });
        }
        while (ready.load() < 4) std::this_thread::yield();
        go = true;
        for (std::thread& t : callers) t.join();
        CHECK_EQ(early.load(), 0);
        CHECK_EQ(count.load(), 200);
    }
}

TEST(repeated_shutdown_and_destructor) {
    Deadline d("repeated_shutdown_and_destructor");
    std::atomic<int> count{0};
    {
        ThreadPool pool(2);
        for (int i = 0; i < 10; ++i) pool.submit([&] { ++count; });
        pool.shutdown();
        pool.shutdown();
    }
    CHECK_EQ(count.load(), 10);
}

TEST(exceptions_never_stop_workers) {
    Deadline d("exceptions_never_stop_workers");
    std::atomic<int> count{0};
    ThreadPool pool(2);
    for (int i = 0; i < 40; ++i) {
        if (i % 2) {
            pool.submit([] { throw std::runtime_error("boom"); });
        } else {
            pool.submit([&] { ++count; });
        }
    }
    pool.wait_idle();
    CHECK_EQ(pool.failed(), std::size_t(20));
    CHECK_EQ(count.load(), 20);
}

TEST_MAIN
