#include <atomic>
#include <chrono>
#include <cstdlib>
#include <stdexcept>

#include "mini_test.hpp"
#include "pool.hpp"

// Fails the named test and ends the process if the scope is not left in time.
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

TEST(runs_every_task) {
    Deadline d("runs_every_task");
    std::atomic<int> count{0};
    ThreadPool pool(4);
    for (int i = 0; i < 200; ++i) pool.submit([&] { ++count; });
    pool.wait_idle();
    CHECK_EQ(count.load(), 200);
}

TEST(wait_idle_waits_for_running_task) {
    Deadline d("wait_idle_waits_for_running_task");
    for (int round = 0; round < 3; ++round) {
        ThreadPool pool(2);
        Gate gate, started;
        std::atomic<bool> finished{false};
        pool.submit([&] {
            started.release();
            gate.wait();
            finished = true;
        });
        started.wait();
        CHECK_EQ(pool.pending(), std::size_t(1));
        std::thread opener([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            gate.release();
        });
        pool.wait_idle();
        CHECK(finished.load());
        opener.join();
    }
}

TEST(shutdown_finishes_queued_tasks) {
    Deadline d("shutdown_finishes_queued_tasks");
    std::atomic<int> count{0};
    Gate gate;
    ThreadPool pool(1);
    pool.submit([&] {
        gate.wait();
        ++count;
    });
    for (int i = 0; i < 50; ++i) pool.submit([&] { ++count; });
    std::thread opener([&] {
        while (!pool.stopping()) std::this_thread::yield();
        gate.release();
    });
    pool.shutdown();
    opener.join();
    CHECK_EQ(count.load(), 51);
}

TEST(submit_after_shutdown_throws) {
    Deadline d("submit_after_shutdown_throws");
    ThreadPool pool(2);
    pool.shutdown();
    bool threw = false;
    try {
        pool.submit([] {});
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(throwing_task_is_counted) {
    Deadline d("throwing_task_is_counted");
    std::atomic<int> count{0};
    ThreadPool pool(1);
    pool.submit([] { throw std::logic_error("task failed"); });
    for (int i = 0; i < 10; ++i) pool.submit([&] { ++count; });
    pool.wait_idle();
    CHECK_EQ(pool.failed(), std::size_t(1));
    CHECK_EQ(count.load(), 10);
}

TEST_MAIN
