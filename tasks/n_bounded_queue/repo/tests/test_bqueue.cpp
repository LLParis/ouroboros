#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>

#include "bqueue.hpp"
#include "mini_test.hpp"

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

TEST(fifo_with_capacity_four) {
    BoundedQueue q(4);
    for (int i = 1; i <= 4; ++i) CHECK(q.push(i));
    for (int i = 1; i <= 4; ++i) CHECK_EQ(q.pop().value(), i);
}

TEST(capacity_three_wraps_around) {
    BoundedQueue q(3);
    for (int i = 1; i <= 3; ++i) q.push(i);
    CHECK_EQ(q.pop().value(), 1);
    q.push(4);
    CHECK_EQ(q.size(), std::size_t(3));
    CHECK_EQ(q.pop().value(), 2);
    CHECK_EQ(q.pop().value(), 3);
    CHECK_EQ(q.pop().value(), 4);
}

TEST(pop_drains_after_close) {
    BoundedQueue q(4);
    q.push(5);
    q.push(6);
    q.close();
    CHECK(!q.push(7));
    CHECK_EQ(q.pop().value_or(-1), 5);
    CHECK_EQ(q.pop().value_or(-1), 6);
    CHECK(!q.pop().has_value());
}

TEST(push_all_wakes_every_consumer) {
    Deadline d("push_all_wakes_every_consumer");
    BoundedQueue q(4);
    int got[2] = {0, 0};
    std::thread a([&] { got[0] = q.pop().value_or(-1); });
    std::thread b([&] { got[1] = q.pop().value_or(-1); });
    while (q.waiting_pops() < 2) std::this_thread::yield();
    CHECK(q.push_all({7, 8}));
    a.join();
    b.join();
    CHECK_EQ(std::min(got[0], got[1]), 7);
    CHECK_EQ(std::max(got[0], got[1]), 8);
}

TEST(close_releases_blocked_producer) {
    Deadline d("close_releases_blocked_producer");
    BoundedQueue q(1);
    q.push(1);
    bool result = true;
    std::thread producer([&] { result = q.push(2); });
    while (q.waiting_pushes() < 1) std::this_thread::yield();
    q.close();
    producer.join();
    CHECK(!result);
    CHECK_EQ(q.size(), std::size_t(1));
}

TEST_MAIN
