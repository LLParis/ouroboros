#include "running_stats.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

void RunningStats::add(double x, double w) {
    if (!std::isfinite(x)) throw std::invalid_argument("RunningStats::add: sample must be finite");
    ++count_;
    const double n = weight_ + w;
    const double d = x - mean_;
    const double r = w / n;
    m3_ += d * d * d * weight_ * w * (weight_ - w) / (n * n) - 3.0 * d * r * m2_;
    mean_ += d * r;
    m2_ += d * (x - mean_);
    weight_ = n;
    min_ = std::min(min_, x);
    max_ = std::max(max_, x);
    sum_.add(w * x);
}

void RunningStats::merge(const RunningStats& other) {
    const double na = weight_, nb = other.weight_, n = na + nb;
    const double d = other.mean_ - mean_;
    m3_ = m3_ + other.m3_ + d * d * d * na * nb * (na - nb) / (n * n) + 3.0 * d * (nb * m2_ - na * other.m2_) / n;
    m2_ = m2_ + other.m2_ + d * d * na * nb / n;
    mean_ += d * nb / n;
    weight_ = n;
    count_ += other.count_;
    sum_.add(other.sum_.value());
}

std::size_t RunningStats::count() const { return count_; }

double RunningStats::weight() const { return weight_; }

double RunningStats::sum() const { return sum_.value(); }

double RunningStats::mean() const { return count_ == 0 ? std::numeric_limits<double>::quiet_NaN() : mean_; }

double RunningStats::variance(Variance kind) const {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (kind == Variance::Population) return count_ == 0 ? nan : m2_ / weight_;
    if (count_ < 2) return nan;
    return m2_ / (static_cast<double>(count_) - 1.0);
}

double RunningStats::skewness() const {
    if (count_ == 0 || m2_ == 0.0) return std::numeric_limits<double>::quiet_NaN();
    return std::sqrt(weight_) * m3_ / std::pow(m2_, 1.5);
}

double RunningStats::min() const { return min_; }

double RunningStats::max() const { return max_; }

