#include "heat.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

HeatGrid::HeatGrid(std::size_t nx, std::size_t ny, double dx, double dy, double alpha)
    : nx_(nx), ny_(ny), dx_(dx), dy_(dy), alpha_(alpha) {
    if (nx < 2 || ny < 2 || !(dx > 0.0) || !(dy > 0.0) || !(alpha > 0.0)) {
        throw std::invalid_argument("bad grid");
    }
    u_.assign(nx * ny, 0.0);
    next_.assign(nx * ny, 0.0);
    fixed_cell_.assign(nx * ny, 0);
}

void HeatGrid::fix_side(Side side, double value) {
    side_fixed_[static_cast<int>(side)] = true;
    side_value_[static_cast<int>(side)] = value;
    for (Side s : {Side::Bottom, Side::Top, Side::Left, Side::Right}) {
        int k = static_cast<int>(s);
        if (!side_fixed_[k]) continue;
        bool along_x = s == Side::Bottom || s == Side::Top;
        std::size_t count = along_x ? nx_ : ny_;
        for (std::size_t n = 0; n < count; ++n) {
            std::size_t x = along_x ? n : (s == Side::Left ? 0 : nx_ - 1);
            std::size_t y = along_x ? (s == Side::Bottom ? 0 : ny_ - 1) : n;
            at(x, y) = side_value_[k];
            fixed_cell_[y * nx_ + x] = 1;
        }
    }
}

double HeatGrid::stable_dt() const {
    return 1.0 / (2.0 * alpha_ * (1.0 / (dx_ * dx_) + 1.0 / (dy_ * dy_)));
}

double HeatGrid::step(double dt) {
    if (!(dt > 0.0) || dt > stable_dt()) throw std::invalid_argument("dt out of range");
    const double rx = alpha_ * dt / (dx_ * dx_);
    const double ry = alpha_ * dt / (dy_ * dy_);
    double change = 0.0;
#pragma omp parallel for schedule(static) reduction(max : change)
    for (long y = 0; y < static_cast<long>(ny_); ++y) {
        for (std::size_t x = 0; x < nx_; ++x) {
            const std::size_t i = y * nx_ + x;
            if (fixed_cell_[i]) {
                next_[i] = u_[i];
                continue;
            }
            const double c = u_[i];
            const double w = x > 0 ? u_[i - 1] : u_[i + 1];
            const double e = x + 1 < nx_ ? u_[i + 1] : u_[i - 1];
            const double s = y > 0 ? u_[i - nx_] : u_[i + nx_];
            const double n = y + 1 < static_cast<long>(ny_) ? u_[i + nx_] : u_[i - nx_];
            next_[i] = c + rx * (w - 2.0 * c + e) + ry * (s - 2.0 * c + n);
            change = std::max(change, std::fabs(next_[i] - c));
        }
    }
    u_.swap(next_);
    return change;
}

int HeatGrid::run_until(double dt, double tol, int max_steps) {
    int steps = 0;
    while (steps < max_steps) {
        ++steps;
        if (step(dt) < tol) break;
    }
    return steps;
}
