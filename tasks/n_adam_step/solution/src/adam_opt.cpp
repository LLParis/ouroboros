#include "adam_opt.hpp"

#include <cmath>
#include <stdexcept>

AdamOptimizer::AdamOptimizer(std::size_t size, const AdamConfig& config)
    : cfg_(config), m_(size, 0.0), v_(size, 0.0) {
    const bool ok = cfg_.lr > 0.0 && cfg_.beta1 >= 0.0 && cfg_.beta1 < 1.0 && cfg_.beta2 >= 0.0 &&
                    cfg_.beta2 < 1.0 && cfg_.eps > 0.0 && cfg_.weight_decay >= 0.0 && cfg_.clip_norm >= 0.0;
    if (!ok) throw std::invalid_argument("bad optimizer settings");
}

void AdamOptimizer::step(std::vector<double>& theta, const std::vector<double>& grad) {
    const std::size_t n = m_.size();
    if (theta.size() != n || grad.size() != n) throw std::invalid_argument("size mismatch");
    std::vector<double> g(grad);
    double sq = 0.0;
    for (double x : g) sq += x * x;
    last_norm_ = std::sqrt(sq);
    if (cfg_.clip_norm > 0.0 && last_norm_ > cfg_.clip_norm) {
        const double scale = cfg_.clip_norm / last_norm_;
        for (double& x : g) x *= scale;
    }
    if (cfg_.weight_decay > 0.0 && !cfg_.decoupled) {
        for (std::size_t i = 0; i < n; ++i) g[i] += cfg_.weight_decay * theta[i];
    }
    ++t_;
    const double fix1 = 1.0 - std::pow(cfg_.beta1, static_cast<double>(t_));
    const double fix2 = 1.0 - std::pow(cfg_.beta2, static_cast<double>(t_));
    for (std::size_t i = 0; i < n; ++i) {
        m_[i] = cfg_.beta1 * m_[i] + (1.0 - cfg_.beta1) * g[i];
        v_[i] = cfg_.beta2 * v_[i] + (1.0 - cfg_.beta2) * g[i] * g[i];
        const double m_hat = m_[i] / fix1;
        const double v_hat = v_[i] / fix2;
        const double before = theta[i];
        theta[i] = before - cfg_.lr * m_hat / (std::sqrt(v_hat) + cfg_.eps);
        if (cfg_.decoupled) theta[i] -= cfg_.lr * cfg_.weight_decay * before;
    }
}
