#include "running_stats.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

void RunningStats::add(double x, double w) {
    if (!std::isfinite(x)) throw std::invalid_argument("RunningStats::add: sample must be finite");
    if (!std::isfinite(w) || w < 0.0) throw std::invalid_argument("RunningStats::add: weight must be finite and >= 0");
    if (w == 0.0) return;
    ++count_;
    const double na = weight_;
    const double n = na + w;
    const double d = x - mean_;
    const double r = w / n;
    m3_ += d * d * d * na * w * (na - w) / (n * n) - 3.0 * d * r * m2_;
    m2_ += d * d * na * r;
    mean_ += d * r;
    weight_ = n;
    min_ = std::min(min_, x);
    max_ = std::max(max_, x);
    sum_.add(w * x);
}

void RunningStats::merge(const RunningStats& other) {
    if (other.weight_ == 0.0) return;
    if (weight_ == 0.0) {
        *this = other;
        return;
    }
    const double na = weight_, nb = other.weight_, n = na + nb;
    const double d = other.mean_ - mean_;
    const double m2a = m2_, m2b = other.m2_;
    m3_ = m3_ + other.m3_ + d * d * d * na * nb * (na - nb) / (n * n) + 3.0 * d * (na * m2b - nb * m2a) / n;
    m2_ = m2a + m2b + d * d * na * nb / n;
    mean_ += d * nb / n;
    weight_ = n;
    count_ += other.count_;
    min_ = std::min(min_, other.min_);
    max_ = std::max(max_, other.max_);
    sum_.merge(other.sum_);
}

std::size_t RunningStats::count() const { return count_; }

double RunningStats::weight() const { return weight_; }

double RunningStats::sum() const { return sum_.value(); }

double RunningStats::mean() const { return weight_ == 0.0 ? std::numeric_limits<double>::quiet_NaN() : mean_; }

double RunningStats::variance(Variance kind) const {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (kind == Variance::Population) return weight_ == 0.0 ? nan : m2_ / weight_;
    if (!(weight_ > 1.0)) return nan;
    return m2_ / (weight_ - 1.0);
}

double RunningStats::skewness() const {
    if (weight_ == 0.0 || m2_ == 0.0) return std::numeric_limits<double>::quiet_NaN();
    return std::sqrt(weight_) * m3_ / std::pow(m2_, 1.5);
}

double RunningStats::min() const { return weight_ == 0.0 ? std::numeric_limits<double>::quiet_NaN() : min_; }

double RunningStats::max() const { return weight_ == 0.0 ? std::numeric_limits<double>::quiet_NaN() : max_; }

