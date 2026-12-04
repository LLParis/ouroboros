#include "compensated.hpp"

#include <cmath>
#include <stdexcept>

void CompensatedSum::add(double x) {
    if (!std::isfinite(x)) throw std::invalid_argument("CompensatedSum::add: term must be finite");
    const double t = sum_ + x;
    if (std::fabs(sum_) >= std::fabs(x)) {
        comp_ += (sum_ - t) + x;
    } else {
        comp_ += (x - t) + sum_;
    }
    sum_ = t;
}

void CompensatedSum::merge(const CompensatedSum& other) {
    const double s = other.sum_, c = other.comp_;
    add(s);
    add(c);
}

double CompensatedSum::value() const { return sum_ + comp_; }

