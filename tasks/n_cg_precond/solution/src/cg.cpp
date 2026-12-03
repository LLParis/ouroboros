#include "cg.hpp"

#include <cmath>
#include <stdexcept>

static double dot(const std::vector<double>& a, const std::vector<double>& b) {
    double sum = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
    return sum;
}

CgResult pcg(const Op& A, const Op& M, const std::vector<double>& b, std::vector<double>& x, double tol,
             int max_iter) {
    if (x.size() != b.size()) throw std::invalid_argument("x and b differ in length");
    if (dot(b, b) == 0.0) {
        x.assign(b.size(), 0.0);
        return {0, true};
    }
    const double target = tol * std::sqrt(dot(b, b));
    std::vector<double> r = A(x);
    for (std::size_t i = 0; i < r.size(); ++i) r[i] = b[i] - r[i];
    if (std::sqrt(dot(r, r)) <= target) return {0, true};
    std::vector<double> z = M(r), p = z;
    double rz = dot(r, z);
    for (int it = 1; it <= max_iter; ++it) {
        const std::vector<double> ap = A(p);
        const double alpha = rz / dot(p, ap);
        for (std::size_t i = 0; i < x.size(); ++i) {
            x[i] += alpha * p[i];
            r[i] -= alpha * ap[i];
        }
        if (std::sqrt(dot(r, r)) <= target) return {it, true};
        z = M(r);
        const double rz_next = dot(r, z);
        const double beta = rz_next / rz;
        rz = rz_next;
        for (std::size_t i = 0; i < p.size(); ++i) p[i] = z[i] + beta * p[i];
    }
    return {max_iter, false};
}
