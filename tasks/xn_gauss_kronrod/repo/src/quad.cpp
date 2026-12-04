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
    QuadResult res;
    if (a > b) std::swap(a, b);

    std::function<double(double)> g = f;
    double lo = a, hi = b;
    if (std::isinf(b)) {
        g = [&f, a](double t) {
            const double u = 1.0 - t;
            return f(a + t / u) / u;
        };
        lo = 0.0;
        hi = 1.0;
    } else if (std::isinf(a)) {
        g = [&f, b](double t) {
            const double u = 1.0 - t;
            return f(b + t / u) / (u * u);
        };
        lo = 0.0;
        hi = 1.0;
    }

    auto order = [](const Piece& p, const Piece& q) { return p.error > q.error; };
    std::vector<Piece> parts;
    const RuleResult first = gk15(g, lo, hi);
    parts.push_back({lo, hi, first.value, first.error});
    double error = first.error;
    for (;;) {
        double value = 0.0;
        for (const Piece& p : parts) value += p.value;
        res.value = value;
        if (error <= std::min(options.abs_tol, options.rel_tol * std::fabs(value))) {
            res.converged = true;
            break;
        }
        if (parts.size() > options.max_intervals) break;
        std::pop_heap(parts.begin(), parts.end(), order);
        const Piece p = parts.back();
        parts.pop_back();
        const double mid = 0.5 * (p.lo + p.hi);
        const RuleResult left = gk15(g, p.lo, mid);
        const RuleResult right = gk15(g, mid, p.hi);
        parts.push_back({p.lo, mid, left.value, left.error});
        std::push_heap(parts.begin(), parts.end(), order);
        parts.push_back({mid, p.hi, right.value, right.error});
        std::push_heap(parts.begin(), parts.end(), order);
        error += left.error + right.error;
    }
    res.error = error;
    res.intervals = parts.size();
    res.evaluations = 15 * parts.size();
    return res;
}

