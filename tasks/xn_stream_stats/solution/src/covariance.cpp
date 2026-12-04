#include "covariance.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

// s_ holds mean_x, mean_y, the co-moment sum w (x - mean_x)(y - mean_y) and
// the second moments sum w (x - mean_x)^2 and sum w (y - mean_y)^2.

void CovarianceStats::add(double x, double y, double w) {
    if (!std::isfinite(x) || !std::isfinite(y)) throw std::invalid_argument("CovarianceStats::add: values must be finite");
    if (!std::isfinite(w) || w < 0.0) throw std::invalid_argument("CovarianceStats::add: weight must be finite and >= 0");
    if (w == 0.0) return;
    ++count_;
    const double na = weight_, n = na + w;
    const double dx = x - s_[0], dy = y - s_[1];
    const double r = w / n;
    s_[2] += dx * dy * na * r;
    s_[3] += dx * dx * na * r;
    s_[4] += dy * dy * na * r;
    s_[0] += dx * r;
    s_[1] += dy * r;
    weight_ = n;
}

void CovarianceStats::merge(const CovarianceStats& other) {
    if (other.weight_ == 0.0) return;
    if (weight_ == 0.0) {
        *this = other;
        return;
    }
    const double na = weight_, nb = other.weight_, n = na + nb;
    const double dx = other.s_[0] - s_[0], dy = other.s_[1] - s_[1];
    const double f = na * nb / n;
    s_[2] += other.s_[2] + dx * dy * f;
    s_[3] += other.s_[3] + dx * dx * f;
    s_[4] += other.s_[4] + dy * dy * f;
    s_[0] += dx * nb / n;
    s_[1] += dy * nb / n;
    weight_ = n;
    count_ += other.count_;
}

std::size_t CovarianceStats::count() const { return count_; }

double CovarianceStats::weight() const { return weight_; }

double CovarianceStats::mean_x() const { return weight_ == 0.0 ? std::numeric_limits<double>::quiet_NaN() : s_[0]; }

double CovarianceStats::mean_y() const { return weight_ == 0.0 ? std::numeric_limits<double>::quiet_NaN() : s_[1]; }

double CovarianceStats::covariance(Variance kind) const {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (kind == Variance::Population) return weight_ == 0.0 ? nan : s_[2] / weight_;
    if (!(weight_ > 1.0)) return nan;
    return s_[2] / (weight_ - 1.0);
}

double CovarianceStats::correlation() const {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (weight_ == 0.0 || s_[3] == 0.0 || s_[4] == 0.0) return nan;
    const double r = s_[2] / std::sqrt(s_[3] * s_[4]);
    return std::clamp(r, -1.0, 1.0);
}
