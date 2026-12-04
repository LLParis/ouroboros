#include "quad.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "gk15.hpp"

namespace {

struct Piece {
    double lo, hi, value, error;
};

}  // namespace

QuadResult integrate(const std::function<double(double)>& f, double a, double b, const QuadOptions& options) {
    if (std::isnan(a) || std::isnan(b)) throw std::invalid_argument("integrate: limits must not be NaN");
    if (!(options.abs_tol >= 0.0) || !(options.rel_tol >= 0.0))
        throw std::invalid_argument("integrate: tolerances must be non-negative");
    if (options.abs_tol == 0.0 && options.rel_tol == 0.0)
        throw std::invalid_argument("integrate: at least one tolerance must be positive");
    if (options.max_intervals == 0) throw std::invalid_argument("integrate: max_intervals must be positive");

    QuadResult res;
    if (a == b) {
        res.converged = true;
        return res;
    }
    if (a > b) {
        QuadResult r = integrate(f, b, a, options);
        r.value = -r.value;
        return r;
    }

    std::size_t calls = 0;
    std::function<double(double)> g;
    double lo = a, hi = b;
    if (std::isinf(a) && std::isinf(b)) {
        g = [&](double t) {
            const double u = 1.0 - t * t;
            ++calls;
            return f(t / u) * (1.0 + t * t) / (u * u);
        };
        lo = -1.0;
        hi = 1.0;
    } else if (std::isinf(b)) {
        g = [&](double t) {
            const double u = 1.0 - t;
            ++calls;
            return f(a + t / u) / (u * u);
        };
        lo = 0.0;
        hi = 1.0;
    } else if (std::isinf(a)) {
        g = [&](double t) {
            const double u = 1.0 - t;
            ++calls;
            return f(b - t / u) / (u * u);
        };
        lo = 0.0;
        hi = 1.0;
    } else {
        g = [&](double x) {
            ++calls;
            return f(x);
        };
    }

    auto by_error = [](const Piece& p, const Piece& q) { return p.error < q.error; };
    std::vector<Piece> parts;
    const RuleResult first = gk15(g, lo, hi);
    parts.push_back({lo, hi, first.value, first.error});
    for (;;) {
        double value = 0.0, error = 0.0;
        for (const Piece& p : parts) {
            value += p.value;
            error += p.error;
        }
        res.value = value;
        res.error = error;
        if (error <= std::max(options.abs_tol, options.rel_tol * std::fabs(value))) {
            res.converged = true;
            break;
        }
        if (parts.size() >= options.max_intervals) break;
        std::pop_heap(parts.begin(), parts.end(), by_error);
        const Piece p = parts.back();
        const double mid = 0.5 * (p.lo + p.hi);
        if (!(mid > p.lo && mid < p.hi)) {
            std::push_heap(parts.begin(), parts.end(), by_error);
            break;
        }
        parts.pop_back();
        const RuleResult left = gk15(g, p.lo, mid);
        const RuleResult right = gk15(g, mid, p.hi);
        parts.push_back({p.lo, mid, left.value, left.error});
        std::push_heap(parts.begin(), parts.end(), by_error);
        parts.push_back({mid, p.hi, right.value, right.error});
        std::push_heap(parts.begin(), parts.end(), by_error);
    }
    res.intervals = parts.size();
    res.evaluations = calls;
    return res;
}
