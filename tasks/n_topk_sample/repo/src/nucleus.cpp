#include "nucleus.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <utility>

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

}  // namespace

std::vector<double> top_k_filter(const std::vector<double>& w, std::size_t k) {
    checked_total(w);
    if (k == 0) throw std::invalid_argument("k must be positive");
    if (k >= w.size()) return w;
    std::vector<double> sorted(w);
    std::sort(sorted.begin(), sorted.end(), std::greater<double>());
    const double cutoff = sorted[k - 1];
    std::vector<double> out(w.size(), 0.0);
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i] >= cutoff) out[i] = w[i];
    }
    return out;
}

std::vector<double> top_p_filter(const std::vector<double>& w, double top_p) {
    checked_total(w);
    if (!(top_p > 0.0 && top_p <= 1.0)) throw std::invalid_argument("top_p must be in (0, 1]");
    std::vector<std::pair<double, std::size_t>> ranked;
    for (std::size_t i = 0; i < w.size(); ++i) ranked.emplace_back(w[i], i);
    std::sort(ranked.rbegin(), ranked.rend());
    std::vector<double> out(w.size(), 0.0);
    double kept = 0.0;
    for (const auto& [weight, index] : ranked) {
        if (kept + weight > top_p) break;
        out[index] = weight;
        kept += weight;
    }
    for (double& x : out) x /= kept;
    return out;
}

std::size_t sample_index(const std::vector<double>& w, double u) {
    checked_total(w);
    if (!(u >= 0.0 && u < 1.0)) throw std::invalid_argument("u must be in [0, 1)");
    double cum = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i) {
        cum += w[i];
        if (u <= cum) return i;
    }
    return w.size() - 1;
}
