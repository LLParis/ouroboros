#include "spline.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>

#include "locate.hpp"
#include "tridiag.hpp"

namespace {

// S' on segment i, evaluated at t (t need not lie inside the segment).
double segment_slope(const Spline& s, std::size_t i, double t) {
    const double h = s.x[i + 1] - s.x[i];
    const double a = (s.x[i + 1] - t) / h;
    const double b = (t - s.x[i]) / h;
    return (s.y[i + 1] - s.y[i]) / h - (3.0 * a * a - 1.0) / 6.0 * h * s.m[i] +
           (3.0 * b * b - 1.0) / 6.0 * h * s.m[i + 1];
}

// The integral of S over segment i from its left knot to x[i] + b * h.
double segment_area(const Spline& s, std::size_t i, double b) {
    const double h = s.x[i + 1] - s.x[i];
    const double ramp = b - b * b / 2.0;
    const double a4 = (1.0 - (1.0 - b) * (1.0 - b) * (1.0 - b) * (1.0 - b)) / 4.0;
    const double b4 = b * b * b * b / 4.0;
    return h * (s.y[i] * ramp + s.y[i + 1] * b * b / 2.0 +
                h * h / 6.0 * (s.m[i] * (a4 - ramp) + s.m[i + 1] * (b4 - b * b / 2.0)));
}

// The integral of S from the first knot to t.
double area_from_start(const Spline& s, double t) {
    const std::size_t n = s.x.size();
    if (t <= s.x.front()) {
        const double u = t - s.x.front();
        return s.y.front() * u + segment_slope(s, 0, s.x.front()) * u * u / 2.0;
    }
    const std::size_t last = t >= s.x.back() ? n - 1 : locate(s.x, t);
    double total = 0.0;
    for (std::size_t i = 0; i < last && i + 1 < n; ++i) total += segment_area(s, i, 1.0);
    if (last == n - 1) {
        const double u = t - s.x.back();
        return total + s.y.back() * u + segment_slope(s, n - 2, s.x.back()) * u * u / 2.0;
    }
    return total + segment_area(s, last, (t - s.x[last]) / (s.x[last + 1] - s.x[last]));
}

// Throws unless the data describe a valid knot sequence.
void check_data(const std::vector<double>& x, const std::vector<double>& y) {
    const std::size_t n = x.size();
    if (n < 2 || y.size() != n) throw std::invalid_argument("make_spline: need matching x and y, two points or more");
    for (std::size_t i = 0; i < n; ++i) {
        if (!std::isfinite(x[i]) || !std::isfinite(y[i])) throw std::invalid_argument("make_spline: non-finite data");
        if (i > 0 && !(x[i] > x[i - 1])) throw std::invalid_argument("make_spline: knots must increase strictly");
    }
}

}  // namespace

Spline make_spline(const std::vector<double>& x, const std::vector<double>& y) {
    const std::size_t n = x.size();
    check_data(x, y);
    Spline s;
    s.x = x;
    s.y = y;
    s.m.assign(n, 0.0);
    if (n == 2) return s;
    // One equation per interior knot; the unknowns are the interior m.
    const std::size_t k = n - 2;
    std::vector<double> lower(k), diag(k), upper(k), rhs(k);
    for (std::size_t j = 0; j < k; ++j) {
        const std::size_t i = j + 1;
        const double hl = x[i] - x[i - 1];
        const double hr = x[i + 1] - x[i];
        lower[j] = hl;
        diag[j] = 2.0 * (hl + hr);
        upper[j] = hr;
        rhs[j] = 6.0 * ((y[i + 1] - y[i]) / hr - (y[i] - y[i - 1]) / hl);
    }
    const std::vector<double> inner = solve_tridiagonal(lower, diag, upper, rhs);
    for (std::size_t j = 0; j < k; ++j) s.m[j + 1] = inner[j];
    return s;
}

Spline make_clamped_spline(const std::vector<double>& x, const std::vector<double>& y, double slope_first,
                           double slope_last) {
    const std::size_t n = x.size();
    check_data(x, y);
    if (!std::isfinite(slope_first) || !std::isfinite(slope_last))
        throw std::invalid_argument("make_clamped_spline: non-finite slope");
    // One equation per knot; the end equations pin the end slopes.
    std::vector<double> lower(n, 0.0), diag(n, 0.0), upper(n, 0.0), rhs(n, 0.0);
    const double h0 = x[1] - x[0];
    diag[0] = 2.0 * h0;
    upper[0] = h0;
    rhs[0] = 6.0 * ((y[1] - y[0]) / h0 - slope_first);
    for (std::size_t i = 1; i + 1 < n; ++i) {
        const double hl = x[i] - x[i - 1];
        const double hr = x[i + 1] - x[i];
        lower[i] = hl;
        diag[i] = 2.0 * (hl + hr);
        upper[i] = hr;
        rhs[i] = 6.0 * ((y[i + 1] - y[i]) / hr - (y[i] - y[i - 1]) / hl);
    }
    const double hn = x[n - 1] - x[n - 2];
    lower[n - 1] = hn;
    diag[n - 1] = 2.0 * hn;
    rhs[n - 1] = 6.0 * (slope_last - (y[n - 1] - y[n - 2]) / hn);
    Spline s;
    s.x = x;
    s.y = y;
    s.m = solve_tridiagonal(lower, diag, upper, rhs);
    return s;
}

double spline_value(const Spline& s, double t) {
    if (t < s.x.front()) return s.y.front() + segment_slope(s, 0, s.x.front()) * (t - s.x.front());
    if (t > s.x.back()) return s.y.back() + segment_slope(s, s.x.size() - 2, s.x.back()) * (t - s.x.back());
    const std::size_t i = locate(s.x, t);
    const double h = s.x[i + 1] - s.x[i];
    const double a = (s.x[i + 1] - t) / h;
    const double b = (t - s.x[i]) / h;
    return a * s.y[i] + b * s.y[i + 1] + ((a * a * a - a) * s.m[i] + (b * b * b - b) * s.m[i + 1]) * h * h / 6.0;
}

double spline_slope(const Spline& s, double t) {
    if (t < s.x.front()) return segment_slope(s, 0, s.x.front());
    if (t > s.x.back()) return segment_slope(s, s.x.size() - 2, s.x.back());
    return segment_slope(s, locate(s.x, t), t);
}

double spline_integral(const Spline& s, double a, double b) {
    return area_from_start(s, b) - area_from_start(s, a);
}

std::vector<double> spline_resample(const Spline& s, double t0, double t1, std::size_t count) {
    std::vector<double> out(count);
    for (std::size_t j = 0; j < count; ++j) {
        // The last sample uses t1 itself, not a rounded sum of steps.
        const double t = j + 1 == count && count > 1 ? t1 : t0 + static_cast<double>(j) * (t1 - t0) / static_cast<double>(count > 1 ? count - 1 : 1);
        out[j] = spline_value(s, t);
    }
    return out;
}
