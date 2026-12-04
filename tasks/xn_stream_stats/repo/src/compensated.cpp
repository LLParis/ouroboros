#include "compensated.hpp"

void CompensatedSum::add(double x) {
    const double y = x - comp_;
    const double t = sum_ + y;
    comp_ = (t - sum_) - y;
    sum_ = t;
}

void CompensatedSum::merge(const CompensatedSum& other) { add(other.value()); }

double CompensatedSum::value() const { return sum_; }

