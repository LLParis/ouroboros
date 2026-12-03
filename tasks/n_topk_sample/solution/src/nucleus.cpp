#include "nucleus.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace {

double checked_total(const std::vector<double>& w) {
    if (w.empty()) throw std::invalid_argument("no weights");
    double total = 0.0;
    for (double x : w) {
        if (!(x >= 0.0) || !std::isfinite(x)) throw std::invalid_argument("weights must be finite and non-negative");
        total += x;
    }
    if (!(total > 0.0)) throw std::invalid_argument("weights sum to zero");
    return total;
}

// Indices in rank order: larger weight first, lower index first among equals.
std::vector<std::size_t> ranking(const std::vector<double>& w) {
    std::vector<std::size_t> order(w.size());
    std::iota(order.begin(), order.end(), std::size_t(0));
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return w[a] > w[b] || (w[a] == w[b] && a < b);
    });
    return order;
}

}  // namespace

std::vector<double> top_k_filter(const std::vector<double>& w, std::size_t k) {
    checked_total(w);
    if (k == 0) throw std::invalid_argument("k must be positive");
    const std::vector<std::size_t> order = ranking(w);
    const std::size_t count = std::min(k, w.size());
    std::vector<double> out(w.size(), 0.0);
    double kept = 0.0;
    for (std::size_t j = 0; j < count; ++j) {
        out[order[j]] = w[order[j]];
        kept += w[order[j]];
    }
    for (double& x : out) x /= kept;
    return out;
}

std::vector<double> top_p_filter(const std::vector<double>& w, double top_p) {
    const double total = checked_total(w);
    if (!(top_p > 0.0 && top_p <= 1.0)) throw std::invalid_argument("top_p must be in (0, 1]");
    const std::vector<std::size_t> order = ranking(w);
    std::vector<double> out(w.size(), 0.0);
    double kept = 0.0;
    for (std::size_t index : order) {
        out[index] = w[index];
        kept += w[index];
        if (kept / total >= top_p) break;
    }
    for (double& x : out) x /= kept;
    return out;
}

std::size_t sample_index(const std::vector<double>& w, double u) {
    const double total = checked_total(w);
    if (!(u >= 0.0 && u < 1.0)) throw std::invalid_argument("u must be in [0, 1)");
    double cum = 0.0;
    std::size_t last = 0;
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i] == 0.0) continue;
        cum += w[i];
        last = i;
        if (cum / total > u) return i;
    }
    return last;
}
