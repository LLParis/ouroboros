#include <atomic>
#include <chrono>
#include <cstdlib>
#include <string>

#include "barrier.hpp"
#include "mini_test.hpp"
#include "scan.hpp"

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

static std::vector<long> serial(const std::vector<long>& in, long init) {
    std::vector<long> out;
    for (long v : in) out.push_back(init += v);
    return out;
}

static std::vector<long> numbers(std::size_t n) {
    std::vector<long> v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = long(i % 7) - 2;
    return v;
}

static const auto plus = [](long a, long b) { return a + b; };

TEST(single_thread) {
    std::vector<long> in = numbers(10);
    CHECK(parallel_scan(in, 0L, plus, 1) == serial(in, 0));
}

TEST(sum_even_split) {
    std::vector<long> in = numbers(1000);
    CHECK(parallel_scan(in, 0L, plus, 4) == serial(in, 0));
}

TEST(sum_uneven_split) {
    std::vector<long> in = numbers(1003);
    CHECK(parallel_scan(in, 5L, plus, 4) == serial(in, 5));
}

TEST(fewer_items_than_threads) {
    std::vector<long> in = numbers(3);
    CHECK(parallel_scan(in, 0L, plus, 8) == serial(in, 0));
}

TEST(concatenation_keeps_order) {
    std::vector<std::string> in{"a", "b", "c", "d", "e", "f", "g"};
    auto cat = [](const std::string& x, const std::string& y) { return x + y; };
    std::vector<std::string> out = parallel_scan(in, std::string(">"), cat, 3);
    CHECK_EQ(out[0], std::string(">a"));
    CHECK_EQ(out[3], std::string(">abcd"));
    CHECK_EQ(out[6], std::string(">abcdefg"));
}

TEST(barrier_many_rounds) {
    Deadline d("barrier_many_rounds");
    const int threads = 4, rounds = 3000;
    Barrier barrier(threads);
    std::atomic<int> arrivals{0}, bad{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&] {
            for (int r = 1; r <= rounds; ++r) {
                ++arrivals;
                barrier.wait();
                if (arrivals.load() < r * threads) ++bad;
                barrier.wait();
            }
        });
    }
    for (std::thread& t : pool) t.join();
    CHECK_EQ(bad.load(), 0);
}

TEST_MAIN
