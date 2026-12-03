#include "accum.hpp"

#include <cmath>
#include <stdexcept>

double comp_sum(const std::vector<double>& x) {
    double sum = 0.0, carry = 0.0;
    for (double v : x) {
        const double y = v - carry;
        const double t = sum + y;
        carry = (t - sum) - y;
        sum = t;
    }
    return sum;
}

double comp_dot(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size()) throw std::invalid_argument("length mismatch");
    double sum = 0.0, tail = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const double prod = a[i] * b[i];
        const double prod_err = std::fma(a[i], b[i], -prod);
        const double t = sum + prod;
        const double add_err = prod - (t - sum);
        sum = t;
        tail += add_err + prod_err;
    }
    return sum + tail;
}

void RunningStats::add(double x) {
    ++n_;
    mean_ += (x - mean_) / static_cast<double>(n_);
    m2_ += (x - mean_) * (x - mean_);
}

void RunningStats::merge(const RunningStats& other) {
    if (other.n_ == 0) return;
    const double mine = static_cast<double>(n_), theirs = static_cast<double>(other.n_);
    mean_ = (mine * mean_ + theirs * other.mean_) / (mine + theirs);
    const double gap = other.mean_ - mean_;
    m2_ += other.m2_ + gap * gap * mine * theirs / (mine + theirs);
    n_ += other.n_;
}

double RunningStats::mean() const { return mean_; }

double RunningStats::variance() const { return m2_ / static_cast<double>(n_ - 1); }

double RunningStats::population_variance() const { return m2_ / static_cast<double>(n_); }
