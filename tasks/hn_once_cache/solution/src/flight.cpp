#include "flight.hpp"

#include <stdexcept>

double Flight::wait() {
    std::unique_lock<std::mutex> lock(mu_);
    cv_.wait(lock, [this] { return done_; });
    if (error_) std::rethrow_exception(error_);
    return value_;
}

void Flight::fulfil(double value) {
    std::lock_guard<std::mutex> lock(mu_);
    if (done_) throw std::logic_error("flight completed twice");
    value_ = value;
    done_ = true;
    cv_.notify_all();
}

void Flight::fail(std::exception_ptr error) {
    std::lock_guard<std::mutex> lock(mu_);
    if (done_) throw std::logic_error("flight completed twice");
    error_ = error;
    done_ = true;
    cv_.notify_all();
}
