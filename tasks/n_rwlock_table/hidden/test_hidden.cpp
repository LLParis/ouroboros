#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>

#include "mini_test.hpp"
#include "table.hpp"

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

TEST(writers_exclude_everyone) {
    Deadline d("writers_exclude_everyone");
    RwLock l;
    long x = 0, y = 0;
    std::atomic<int> torn{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 3; ++i) {
        pool.emplace_back([&] {
            for (int k = 0; k < 3000; ++k) {
                l.lock();
                ++x;
                ++y;
                l.unlock();
            }
        });
        pool.emplace_back([&] {
            for (int k = 0; k < 3000; ++k) {
                l.lock_shared();
                if (x != y) ++torn;
                l.unlock_shared();
            }
        });
    }
    for (std::thread& t : pool) t.join();
    CHECK_EQ(torn.load(), 0);
    CHECK_EQ(x, 9000L);
}

TEST(waiting_writer_goes_before_later_reader) {
    Deadline d("waiting_writer_goes_before_later_reader");
    RwLock l;
    l.lock_shared();
    std::mutex om;
    std::vector<int> order;
    std::thread w([&] {
        l.lock();
        std::lock_guard<std::mutex> g(om);
        order.push_back(1);
        l.unlock();
    });
    while (l.waiting_writers() < 1) std::this_thread::yield();
    std::thread r([&] {
        l.lock_shared();
        {
            std::lock_guard<std::mutex> g(om);
            order.push_back(2);
        }
        l.unlock_shared();
    });
    while (l.waiting_readers() < 1) std::this_thread::yield();
    l.unlock_shared();
    w.join();
    r.join();
    CHECK(order == std::vector<int>({1, 2}));
}

TEST(five_readers_enter_together) {
    Deadline d("five_readers_enter_together");
    RwLock l;
    l.lock();
    std::atomic<int> inside{0};
    std::vector<std::thread> readers;
    for (int i = 0; i < 5; ++i) {
        readers.emplace_back([&] {
            l.lock_shared();
            ++inside;
            while (inside.load() < 5) std::this_thread::yield();
            l.unlock_shared();
        });
    }
    while (l.waiting_readers() < 5) std::this_thread::yield();
    l.unlock();
    for (std::thread& t : readers) t.join();
    CHECK_EQ(inside.load(), 5);
}

TEST(readers_resume_after_queue_of_writers) {
    Deadline d("readers_resume_after_queue_of_writers");
    RwLock l;
    l.lock();
    std::atomic<int> writes{0}, reads{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < 3; ++i) {
        pool.emplace_back([&] {
            l.lock();
            ++writes;
            l.unlock();
        });
    }
    while (l.waiting_writers() < 3) std::this_thread::yield();
    for (int i = 0; i < 4; ++i) {
        pool.emplace_back([&] {
            l.lock_shared();
            ++reads;
            while (reads.load() < 4) std::this_thread::yield();
            l.unlock_shared();
        });
    }
    while (l.waiting_readers() < 4) std::this_thread::yield();
    l.unlock();
    for (std::thread& t : pool) t.join();
    CHECK_EQ(writes.load(), 3);
    CHECK_EQ(reads.load(), 4);
    CHECK(l.try_lock_shared());
    l.unlock_shared();
}

TEST(try_lock_shared_states) {
    Deadline d("try_lock_shared_states");
    RwLock l;
    CHECK(l.try_lock_shared());
    std::thread writer([&] {
        l.lock();
        l.unlock();
    });
    while (l.waiting_writers() < 1) std::this_thread::yield();
    const bool while_writer_waits = l.try_lock_shared();
    if (while_writer_waits) l.unlock_shared();
    l.unlock_shared();
    writer.join();
    CHECK(!while_writer_waits);
    l.lock();
    std::atomic<bool> got{true};
    std::thread probe([&] { got = l.try_lock_shared(); });
    probe.join();
    CHECK(!got.load());
    l.unlock();
    CHECK(l.try_lock_shared());
    l.unlock_shared();
}

TEST(many_new_keys_from_many_threads) {
    Deadline d("many_new_keys_from_many_threads");
    Table t;
    std::vector<std::thread> pool;
    for (int w = 0; w < 4; ++w) {
        pool.emplace_back([&, w] {
            for (int i = 0; i < 500; ++i) {
                t.add("t" + std::to_string(w) + "_" + std::to_string(i), 1);
                t.add("shared", 1);
            }
        });
    }
    for (std::thread& th : pool) th.join();
    CHECK_EQ(t.size(), std::size_t(2001));
    CHECK_EQ(t.total(), 4000L);
    CHECK_EQ(t.get("shared").value_or(0), 2000L);
}

TEST(lookups_during_inserts) {
    Deadline d("lookups_during_inserts");
    Table t;
    for (int k = 0; k < 20; ++k) t.add("base" + std::to_string(k), k);
    std::atomic<bool> stop{false};
    std::atomic<int> wrong{0};
    std::vector<std::thread> readers;
    for (int r = 0; r < 2; ++r) {
        readers.emplace_back([&] {
            while (!stop) {
                for (int k = 0; k < 20; ++k) {
                    if (t.get("base" + std::to_string(k)).value_or(-1) < k) ++wrong;
                }
                if (t.get("absent").has_value()) ++wrong;
            }
        });
    }
    std::thread writer([&] {
        for (int i = 0; i < 2000; ++i) {
            t.add("new" + std::to_string(i), 1);
            t.add("base" + std::to_string(i % 20), 1);
        }
    });
    writer.join();
    stop = true;
    for (std::thread& th : readers) th.join();
    CHECK_EQ(wrong.load(), 0);
    CHECK_EQ(t.size(), std::size_t(2020));
}

TEST_MAIN
