#pragma once
#include <condition_variable>
#include <exception>
#include <mutex>

// The result slot of one computation that any number of threads wait for.
// Exactly one of fulfil() and fail() is called, once.
class Flight {
public:
    // Blocks until the flight is complete, then returns the value or
    // rethrows the stored exception. Any number of threads may wait, before
    // or after completion, and every one of them must return.
    double wait();

    // Complete the flight. A second completion of either kind throws
    // std::logic_error and changes nothing.
    void fulfil(double value);
    void fail(std::exception_ptr error);

private:
    std::mutex mu_;
    std::condition_variable cv_;
    bool done_ = false;
    double value_ = 0.0;
    std::exception_ptr error_;
};
