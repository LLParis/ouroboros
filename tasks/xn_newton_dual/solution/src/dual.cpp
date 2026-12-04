#include "dual.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

// The gradient ca * a.grad + cb * b.grad, following the conventions of
// dual.hpp for constants and sizes.
std::vector<double> blend(const Dual& a, double ca, const Dual& b, double cb) {
    if (!a.grad.empty() && !b.grad.empty() && a.grad.size() != b.grad.size())
        throw std::invalid_argument("Dual: gradients of different sizes");
    std::vector<double> g(std::max(a.grad.size(), b.grad.size()), 0.0);
    for (std::size_t i = 0; i < a.grad.size(); ++i) {
        if (a.grad[i] != 0.0) g[i] += ca * a.grad[i];
    }
    for (std::size_t i = 0; i < b.grad.size(); ++i) {
        if (b.grad[i] != 0.0) g[i] += cb * b.grad[i];
    }
    return g;
}

// A function of one operand with the given value and derivative.
Dual chain(const Dual& a, double value, double slope) {
    Dual r(value);
    r.grad = blend(a, slope, Dual(), 0.0);
    return r;
}

}  // namespace

Dual variable(double value, std::size_t index, std::size_t count) {
    if (index >= count) throw std::invalid_argument("variable: index out of range");
    Dual r(value);
    r.grad.assign(count, 0.0);
    r.grad[index] = 1.0;
    return r;
}

Dual operator+(const Dual& a, const Dual& b) {
    Dual r(a.val + b.val);
    r.grad = blend(a, 1.0, b, 1.0);
    return r;
}

Dual operator-(const Dual& a, const Dual& b) {
    Dual r(a.val - b.val);
    r.grad = blend(a, 1.0, b, -1.0);
    return r;
}

Dual operator*(const Dual& a, const Dual& b) {
    Dual r(a.val * b.val);
    r.grad = blend(a, b.val, b, a.val);
    return r;
}

Dual operator/(const Dual& a, const Dual& b) {
    Dual r(a.val / b.val);
    r.grad = blend(a, 1.0 / b.val, b, -a.val / (b.val * b.val));
    return r;
}

Dual operator-(const Dual& a) { return chain(a, -a.val, -1.0); }

Dual sqrt(const Dual& a) {
    const double root = std::sqrt(a.val);
    return chain(a, root, 0.5 / root);
}

Dual exp(const Dual& a) {
    const double e = std::exp(a.val);
    return chain(a, e, e);
}

Dual log(const Dual& a) { return chain(a, std::log(a.val), 1.0 / a.val); }

Dual sin(const Dual& a) { return chain(a, std::sin(a.val), std::cos(a.val)); }

Dual cos(const Dual& a) { return chain(a, std::cos(a.val), -std::sin(a.val)); }

Dual pow(const Dual& a, double p) {
    return chain(a, std::pow(a.val, p), p * std::pow(a.val, p - 1.0));
}

Dual hypot(const Dual& a, const Dual& b) {
    const double length = std::hypot(a.val, b.val);
    Dual r(length);
    if (length == 0.0) {
        r.grad = blend(a, 0.0, b, 0.0);
    } else {
        r.grad = blend(a, a.val / length, b, b.val / length);
    }
    return r;
}

Dual atan2(const Dual& y, const Dual& x) {
    if (x.val == 0.0 && y.val == 0.0) throw std::domain_error("atan2: undefined at the origin");
    Dual r(std::atan2(y.val, x.val));
    // Scale first so that the squares cannot overflow.
    const double scale = std::max(std::fabs(x.val), std::fabs(y.val));
    const double xs = x.val / scale, ys = y.val / scale;
    const double denom = (xs * xs + ys * ys) * scale;
    r.grad = blend(y, xs / denom, x, -ys / denom);
    return r;
}

