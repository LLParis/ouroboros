#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

// Reports the named test as failed and ends the process if the scope is not
// left within ten seconds, so a deadlock cannot hang the test run.
class StallGuard {
public:
    explicit StallGuard(const char* test)
        : thread_([this, test] {
              std::unique_lock<std::mutex> lock(mu_);
              if (!cv_.wait_for(lock, std::chrono::seconds(10), [this] { return done_; })) {
                  std::printf("FAIL %s: stalled for 10 s\n", test);
                  std::fflush(stdout);
                  std::_Exit(1);
              }
          }) {}
    ~StallGuard() {
        {
            std::lock_guard<std::mutex> lock(mu_);
            done_ = true;
        }
        cv_.notify_all();
        thread_.join();
    }

private:
    std::mutex mu_;
    std::condition_variable cv_;
    bool done_ = false;
    std::thread thread_;
};
