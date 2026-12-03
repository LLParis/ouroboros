#include <atomic>
#include <chrono>
#include <cstdlib>
#include <stdexcept>
#include <thread>

#include "bqueue.hpp"
#include "mini_test.hpp"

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

static void run_mpmc(std::size_t capacity, int producers, int consumers, int per_producer, bool check_order) {
    BoundedQueue q(capacity);
    std::vector<std::thread> threads;
    std::vector<std::vector<int>> seen(consumers);
    for (int p = 0; p < producers; ++p) {
        threads.emplace_back([&, p] {
            for (int i = 0; i < per_producer; ++i) q.push(p * 1000000 + i);
        });
    }
    std::vector<std::thread> takers;
    std::atomic<bool> over{false};
    for (int c = 0; c < consumers; ++c) {
        takers.emplace_back([&, c] {
            while (auto v = q.pop()) {
                seen[c].push_back(*v);
                if (q.size() > capacity) over = true;
            }
        });
    }
    for (std::thread& t : threads) t.join();
    q.close();
    for (std::thread& t : takers) t.join();
    CHECK(!over.load());
    std::vector<long> count(producers, 0);
    for (auto& list : seen) {
        std::vector<int> last(producers, -1);
        for (int v : list) {
            int p = v / 1000000, i = v % 1000000;
            if (check_order) CHECK(i > last[p]);
            last[p] = i;
            ++count[p];
        }
    }
    for (int p = 0; p < producers; ++p) CHECK_EQ(count[p], long(per_producer));
}

TEST(many_producers_many_consumers) {
    Deadline d("many_producers_many_consumers");
    run_mpmc(7, 4, 4, 3000, true);
}

TEST(odd_capacities_under_load) {
    Deadline d("odd_capacities_under_load");
    for (std::size_t capacity : {1u, 3u, 5u, 6u, 11u}) run_mpmc(capacity, 3, 2, 800, true);
}

TEST(close_wakes_blocked_consumers) {
    Deadline d("close_wakes_blocked_consumers");
    BoundedQueue q(3);
    std::atomic<int> empty{0};
    std::vector<std::thread> takers;
    for (int c = 0; c < 4; ++c) {
        takers.emplace_back([&] {
            if (!q.pop()) ++empty;
        });
    }
    while (q.waiting_pops() < 4) std::this_thread::yield();
    q.close();
    for (std::thread& t : takers) t.join();
    CHECK_EQ(empty.load(), 4);
}

TEST(close_wakes_blocked_producers) {
    Deadline d("close_wakes_blocked_producers");
    BoundedQueue q(2);
    q.push_all({1, 2});
    std::atomic<int> refused{0};
    std::vector<std::thread> makers;
    for (int c = 0; c < 3; ++c) {
        makers.emplace_back([&, c] {
            bool ok = c == 0 ? q.push_all({3, 4}) : q.push(5);
            if (!ok) ++refused;
        });
    }
    while (q.waiting_pushes() < 3) std::this_thread::yield();
    q.close();
    for (std::thread& t : makers) t.join();
    CHECK_EQ(refused.load(), 3);
    CHECK_EQ(q.pop().value_or(-1), 1);
    CHECK_EQ(q.pop().value_or(-1), 2);
    CHECK(!q.pop().has_value());
}

TEST(push_all_blocks_stay_together) {
    Deadline d("push_all_blocks_stay_together");
    BoundedQueue q(6);
    std::vector<std::thread> makers;
    for (int p = 1; p <= 2; ++p) {
        makers.emplace_back([&, p] {
            for (int i = 0; i < 500; ++i) q.push_all({p * 10 + 1, p * 10 + 2, p * 10 + 3});
        });
    }
    std::vector<int> got;
    for (int i = 0; i < 3000; ++i) got.push_back(q.pop().value_or(-1));
    for (std::thread& t : makers) t.join();
    for (std::size_t i = 0; i < got.size(); i += 3) {
        CHECK_EQ(got[i] % 10, 1);
        CHECK_EQ(got[i + 1], got[i] + 1);
        CHECK_EQ(got[i + 2], got[i] + 2);
    }
}

TEST(push_all_wakes_three_consumers) {
    Deadline d("push_all_wakes_three_consumers");
    BoundedQueue q(5);
    std::atomic<int> sum{0};
    std::vector<std::thread> takers;
    for (int c = 0; c < 3; ++c) takers.emplace_back([&] { sum += q.pop().value_or(-100); });
    while (q.waiting_pops() < 3) std::this_thread::yield();
    q.push_all({1, 2, 3});
    for (std::thread& t : takers) t.join();
    CHECK_EQ(sum.load(), 6);
}

TEST(back_to_back_pushes_wake_two_consumers) {
    Deadline d("back_to_back_pushes_wake_two_consumers");
    for (int round = 0; round < 50; ++round) {
        BoundedQueue q(4);
        std::atomic<int> sum{0};
        std::thread a([&] { sum += q.pop().value_or(-100); });
        std::thread b([&] { sum += q.pop().value_or(-100); });
        while (q.waiting_pops() < 2) std::this_thread::yield();
        q.push(1);
        q.push(2);
        a.join();
        b.join();
        CHECK_EQ(sum.load(), 3);
    }
}

TEST(ping_pong_capacity_one) {
    Deadline d("ping_pong_capacity_one");
    BoundedQueue q(1);
    std::thread maker([&] {
        for (int i = 0; i < 2000; ++i) q.push(i);
    });
    for (int i = 0; i < 2000; ++i) CHECK_EQ(q.pop().value_or(-1), i);
    maker.join();
}

TEST(rejects_bad_sizes) {
    int threw = 0;
    try {
        BoundedQueue q(0);
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    BoundedQueue q(2);
    try {
        q.push_all({1, 2, 3});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 2);
    CHECK_EQ(q.size(), std::size_t(0));
}

TEST_MAIN
