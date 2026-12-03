#include "accum.hpp"

#include <cmath>
#include <stdexcept>

double comp_sum(const std::vector<double>& x) {
    double sum = 0.0, carry = 0.0;
    for (double v : x) {
        const double t = sum + v;
        if (std::fabs(sum) >= std::fabs(v)) {
            carry += (sum - t) + v;
        } else {
            carry += (v - t) + sum;
        }
        sum = t;
    }
    return sum + carry;
}

double comp_dot(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size()) throw std::invalid_argument("length mismatch");
    double sum = 0.0, tail = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const double prod = a[i] * b[i];
        const double prod_err = std::fma(a[i], b[i], -prod);
        const double t = sum + prod;
        const double part = t - sum;
        const double add_err = (sum - (t - part)) + (prod - part);
        sum = t;
        tail += add_err + prod_err;
    }
    return sum + tail;
}

void RunningStats::add(double x) {
    ++n_;
    const double before = x - mean_;
    mean_ += before / static_cast<double>(n_);
    m2_ += before * (x - mean_);
}

void RunningStats::merge(const RunningStats& other) {
    if (other.n_ == 0) return;
    const double mine = static_cast<double>(n_), theirs = static_cast<double>(other.n_);
    const double gap = other.mean_ - mean_;
    mean_ += gap * theirs / (mine + theirs);
    m2_ += other.m2_ + gap * gap * mine * theirs / (mine + theirs);
    n_ += other.n_;
}

double RunningStats::mean() const { return mean_; }

double RunningStats::variance() const { return n_ < 2 ? 0.0 : m2_ / static_cast<double>(n_ - 1); }

double RunningStats::population_variance() const { return n_ == 0 ? 0.0 : m2_ / static_cast<double>(n_); }
