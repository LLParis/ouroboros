#include "covariance.hpp"

#include <cmath>
#include <stdexcept>

// s_ holds the weighted sums of x, y, x*y, x*x and y*y.

void CovarianceStats::add(double x, double y, double w) {
    if (!std::isfinite(x) || !std::isfinite(y)) throw std::invalid_argument("CovarianceStats::add: values must be finite");
    ++count_;
    weight_ += w;
    s_[0] += w * x;
    s_[1] += w * y;
    s_[2] += w * x * y;
    s_[3] += w * x * x;
    s_[4] += w * y * y;
}

void CovarianceStats::merge(const CovarianceStats& other) {
    count_ += other.count_;
    weight_ += other.weight_;
    for (int i = 0; i < 5; ++i) s_[i] += other.s_[i];
}

std::size_t CovarianceStats::count() const { return count_; }

double CovarianceStats::weight() const { return weight_; }

double CovarianceStats::mean_x() const { return count_ == 0 ? std::numeric_limits<double>::quiet_NaN() : s_[0] / weight_; }

double CovarianceStats::mean_y() const { return count_ == 0 ? std::numeric_limits<double>::quiet_NaN() : s_[1] / weight_; }

double CovarianceStats::covariance(Variance kind) const {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (count_ == 0) return nan;
    const double c = s_[2] - s_[0] * s_[1] / weight_;
    if (kind == Variance::Population) return c / weight_;
    if (count_ < 2) return nan;
    return c / (static_cast<double>(count_) - 1.0);
}

double CovarianceStats::correlation() const {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (count_ == 0) return nan;
    const double c = s_[2] - s_[0] * s_[1] / weight_;
    const double vx = s_[3] - s_[0] * s_[0] / weight_;
    const double vy = s_[4] - s_[1] * s_[1] / weight_;
    if (vx == 0.0 || vy == 0.0) return nan;
    return c / std::sqrt(vx * vy);
}

