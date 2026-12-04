#include "eigen.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

// Replaces S by transpose(J) S J and V by V J, where J is the plane rotation
// in the coordinates (p, q) that makes S(p, q) zero.
void rotate(Mat& S, Mat& V, std::size_t p, std::size_t q) {
    const std::size_t n = S.rows;
    const double theta = (S.at(q, q) - S.at(p, p)) / (2.0 * S.at(p, q));
    const double t = (theta >= 0.0 ? 1.0 : -1.0) / (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
    const double c = 1.0 / std::sqrt(t * t + 1.0);
    const double s = t * c;
    for (std::size_t k = 0; k < n; ++k) {
        const double skp = S.at(k, p), skq = S.at(k, q);
        S.at(k, p) = c * skp - s * skq;
        S.at(k, q) = s * skp + c * skq;
    }
    for (std::size_t k = 0; k < n; ++k) {
        const double spk = S.at(p, k), sqk = S.at(q, k);
        S.at(p, k) = c * spk - s * sqk;
        S.at(q, k) = s * spk + c * sqk;
    }
    for (std::size_t k = 0; k < n; ++k) {
        const double vkp = V.at(k, p), vkq = V.at(k, q);
        V.at(k, p) = c * vkp - s * vkq;
        V.at(k, q) = s * vkp + c * vkq;
    }
}

}  // namespace

EigenResult symmetric_eigen(const Mat& A) {
    const std::size_t n = A.rows;
    if (n == 0 || A.cols != n) throw std::invalid_argument("symmetric_eigen: matrix must be square");
    Mat S = A;
    double total = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            const double x = A.at(i, j), y = A.at(j, i);
            if (std::fabs(x - y) > 1e-9 * std::max({1.0, std::fabs(x), std::fabs(y)}))
                throw std::invalid_argument("symmetric_eigen: matrix must be symmetric");
            S.at(i, j) = S.at(j, i) = 0.5 * (x + y);
        }
    }
    for (double v : S.a) total += v * v;

    Mat V(n, n);
    for (std::size_t i = 0; i < n; ++i) V.at(i, i) = 1.0;
    const int max_sweeps = 100;
    for (int sweep = 0; sweep < max_sweeps; ++sweep) {
        double off = 0.0;
        for (std::size_t p = 0; p < n; ++p)
            for (std::size_t q = p + 1; q < n; ++q) off += S.at(p, q) * S.at(p, q);
        if (off <= 1e-32 * total) break;
        for (std::size_t p = 0; p < n; ++p) {
            for (std::size_t q = p + 1; q < n; ++q) {
                if (S.at(p, q) == 0.0) continue;
                rotate(S, V, p, q);
                S.at(p, q) = 0.0;
                S.at(q, p) = 0.0;
            }
        }
    }

    // Largest eigenvalue first; the vectors follow their values.
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](std::size_t x, std::size_t y) { return S.at(x, x) > S.at(y, y); });
    EigenResult result;
    result.values.resize(n);
    result.vectors = Mat(n, n);
    for (std::size_t i = 0; i < n; ++i) {
        result.values[i] = S.at(order[i], order[i]);
        for (std::size_t k = 0; k < n; ++k) result.vectors.at(k, i) = V.at(k, order[i]);
    }
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t k = 0; k < n; ++k) {
            const double v = result.vectors.at(k, i);
            if (std::fabs(v) <= 1e-9) continue;
            if (v < 0.0) {
                for (std::size_t r = 0; r < n; ++r) result.vectors.at(r, i) = -result.vectors.at(r, i);
            }
            break;
        }
    }
    return result;
}

