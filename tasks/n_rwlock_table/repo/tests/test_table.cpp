#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>

#include "mini_test.hpp"
#include "table.hpp"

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

TEST(basic_counts) {
    Table t;
    t.add("a", 2);
    t.add("a", 3);
    t.add("b", -1);
    CHECK_EQ(t.get("a").value_or(0), 5L);
    CHECK(!t.get("z").has_value());
    CHECK_EQ(t.size(), std::size_t(2));
    CHECK_EQ(t.total(), 4L);
}

TEST(readers_share_the_lock) {
    Deadline d("readers_share_the_lock");
    RwLock l;
    std::atomic<int> inside{0};
    auto reader = [&] {
        l.lock_shared();
        ++inside;
        while (inside.load() < 2) std::this_thread::yield();
        l.unlock_shared();
    };
    std::thread a(reader), b(reader);
    a.join();
    b.join();
    CHECK_EQ(inside.load(), 2);
}

TEST(writer_release_lets_all_readers_in) {
    Deadline d("writer_release_lets_all_readers_in");
    RwLock l;
    l.lock();
    std::atomic<int> inside{0};
    std::vector<std::thread> readers;
    for (int i = 0; i < 3; ++i) {
        readers.emplace_back([&] {
            l.lock_shared();
            ++inside;
            while (inside.load() < 3) std::this_thread::yield();
            l.unlock_shared();
        });
    }
    while (l.waiting_readers() < 3) std::this_thread::yield();
    l.unlock();
    for (std::thread& t : readers) t.join();
    CHECK_EQ(inside.load(), 3);
}

TEST(waiting_writer_holds_back_new_readers) {
    Deadline d("waiting_writer_holds_back_new_readers");
    RwLock l;
    l.lock_shared();
    std::atomic<bool> wrote{false};
    std::thread writer([&] {
        l.lock();
        wrote = true;
        l.unlock();
    });
    while (l.waiting_writers() < 1) std::this_thread::yield();
    const bool got = l.try_lock_shared();
    if (got) l.unlock_shared();
    l.unlock_shared();
    writer.join();
    CHECK(!got);
    CHECK(wrote.load());
    CHECK(l.try_lock_shared());
    l.unlock_shared();
}

TEST(concurrent_adds_are_counted) {
    Deadline d("concurrent_adds_are_counted");
    Table t;
    for (int k = 0; k < 8; ++k) t.add("k" + std::to_string(k), 0);
    std::vector<std::thread> pool;
    for (int w = 0; w < 4; ++w) {
        pool.emplace_back([&] {
            for (int i = 0; i < 2000; ++i) t.add("k" + std::to_string(i % 8), 1);
        });
    }
    for (std::thread& th : pool) th.join();
    CHECK_EQ(t.total(), 8000L);
    for (int k = 0; k < 8; ++k) CHECK_EQ(t.get("k" + std::to_string(k)).value_or(0), 1000L);
}

TEST(reads_while_writing) {
    Deadline d("reads_while_writing");
    Table t;
    t.add("hot", 0);
    std::atomic<bool> stop{false};
    std::atomic<int> backwards{0};
    std::thread reader([&] {
        long last = 0;
        while (!stop) {
            long v = t.get("hot").value_or(-1);
            if (v < last) ++backwards;
            last = v;
        }
    });
    std::vector<std::thread> writers;
    for (int w = 0; w < 2; ++w) {
        writers.emplace_back([&, w] {
            for (int i = 0; i < 3000; ++i) {
                t.add("hot", 1);
                t.add("w" + std::to_string(w) + "_" + std::to_string(i % 50), 1);
            }
        });
    }
    for (std::thread& th : writers) th.join();
    stop = true;
    reader.join();
    CHECK_EQ(backwards.load(), 0);
    CHECK_EQ(t.get("hot").value_or(0), 6000L);
}

TEST_MAIN
