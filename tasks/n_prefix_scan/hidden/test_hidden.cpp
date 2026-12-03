#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <random>

#include "barrier.hpp"
#include "mini_test.hpp"
#include "scan.hpp"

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

using M2 = std::array<long, 4>;

static M2 mul(const M2& a, const M2& b) {
    const long p = 1000003;
    return {(a[0] * b[0] + a[1] * b[2]) % p, (a[0] * b[1] + a[1] * b[3]) % p, (a[2] * b[0] + a[3] * b[2]) % p,
            (a[2] * b[1] + a[3] * b[3]) % p};
}

TEST(random_sums_every_shape) {
    std::mt19937 gen(1);
    for (std::size_t n : {1u, 2u, 7u, 64u, 1000u, 4097u}) {
        std::vector<long> in(n);
        for (long& v : in) v = long(gen() % 2001) - 1000;
        for (std::size_t threads = 1; threads <= 9; ++threads) {
            long acc = 0;
            std::vector<long> expect;
            for (long v : in) expect.push_back(acc += v);
            CHECK(parallel_scan(in, 0L, [](long a, long b) { return a + b; }, threads) == expect);
        }
    }
}

TEST(init_applied_once) {
    std::vector<long> in(37, 1);
    std::vector<long> out = parallel_scan(in, 100L, [](long a, long b) { return a + b; }, 5);
    for (std::size_t i = 0; i < in.size(); ++i) CHECK_EQ(out[i], long(101 + i));
}

TEST(matrix_products_in_order) {
    std::mt19937 gen(2);
    for (std::size_t n : {5u, 33u, 250u}) {
        std::vector<M2> in(n);
        for (M2& m : in) m = {long(gen() % 7), long(gen() % 7), long(gen() % 7), long(gen() % 7)};
        const M2 init{2, 1, 1, 1};
        for (std::size_t threads : {2u, 3u, 6u}) {
            std::vector<M2> out = parallel_scan(in, init, mul, threads);
            M2 acc = init;
            for (std::size_t i = 0; i < n; ++i) {
                acc = mul(acc, in[i]);
                CHECK(out[i] == acc);
            }
        }
    }
}

TEST(affine_maps_compose_left_to_right) {
    struct Affine {
        double a, b;
    };
    auto then = [](Affine f, Affine g) { return Affine{g.a * f.a, g.a * f.b + g.b}; };
    std::vector<Affine> in;
    for (int i = 0; i < 41; ++i) in.push_back({1.0 + 0.01 * (i % 5), 0.5 * (i % 3) - 0.4});
    std::vector<Affine> out = parallel_scan(in, Affine{1.0, 0.0}, then, 4);
    Affine acc{1.0, 0.0};
    for (std::size_t i = 0; i < in.size(); ++i) {
        acc = then(acc, in[i]);
        CHECK_NEAR(out[i].a, acc.a, 1e-12);
        CHECK_NEAR(out[i].b, acc.b, 1e-12);
    }
}

TEST(empty_input_and_zero_threads) {
    std::vector<long> none;
    CHECK(parallel_scan(none, 3L, [](long a, long b) { return a + b; }, 4).empty());
    bool threw = false;
    try {
        parallel_scan(std::vector<long>{1, 2}, 0L, [](long a, long b) { return a + b; }, 0);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(barrier_stress_six_threads) {
    Deadline d("barrier_stress_six_threads");
    const int threads = 6, rounds = 4000;
    Barrier barrier(threads);
    std::vector<std::atomic<int>> step(threads);
    std::atomic<int> bad{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&, t] {
            for (int r = 1; r <= rounds; ++r) {
                step[t] = r;
                barrier.wait();
                for (int u = 0; u < threads; ++u) {
                    if (step[u].load() < r) ++bad;
                }
            }
        });
    }
    for (std::thread& th : pool) th.join();
    CHECK_EQ(bad.load(), 0);
}

TEST(barrier_reused_by_scans) {
    Deadline d("barrier_reused_by_scans");
    for (std::size_t threads : {2u, 3u, 5u}) {
        Barrier barrier(threads);
        std::atomic<long> total{0};
        std::vector<std::thread> pool;
        for (std::size_t t = 0; t < threads; ++t) {
            pool.emplace_back([&] {
                for (int r = 0; r < 1500; ++r) {
                    ++total;
                    barrier.wait();
                }
            });
        }
        for (std::thread& th : pool) th.join();
        CHECK_EQ(total.load(), long(1500 * threads));
    }
}

TEST_MAIN
