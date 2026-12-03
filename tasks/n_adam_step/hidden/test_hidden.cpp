#include <stdexcept>

#include "adam_opt.hpp"
#include "mini_test.hpp"

// The five numbered steps of the header, written out one entry at a time.
struct RefState {
    std::vector<double> m, v;
    long t = 0;
};

static void ref_step(const AdamConfig& c, RefState& s, std::vector<double>& theta, const std::vector<double>& grad) {
    const std::size_t n = theta.size();
    if (s.m.empty()) {
        s.m.assign(n, 0.0);
        s.v.assign(n, 0.0);
    }
    double norm = 0.0;
    for (double x : grad) norm += x * x;
    norm = std::sqrt(norm);
    const std::vector<double> old(theta);
    ++s.t;
    for (std::size_t i = 0; i < n; ++i) {
        double g = grad[i];
        if (c.clip_norm > 0.0 && norm > c.clip_norm) g = g * (c.clip_norm / norm);
        if (!c.decoupled) g += c.weight_decay * old[i];
        s.m[i] = c.beta1 * s.m[i] + (1.0 - c.beta1) * g;
        s.v[i] = c.beta2 * s.v[i] + (1.0 - c.beta2) * g * g;
        const double m_hat = s.m[i] / (1.0 - std::pow(c.beta1, double(s.t)));
        const double v_hat = s.v[i] / (1.0 - std::pow(c.beta2, double(s.t)));
        theta[i] = old[i] - c.lr * m_hat / (std::sqrt(v_hat) + c.eps);
        if (c.decoupled) theta[i] -= c.lr * c.weight_decay * old[i];
    }
}

// Gradient of 0.5 * sum a_i (theta_i - c_i)^2.
static std::vector<double> bowl_grad(const std::vector<double>& theta) {
    const double a[3] = {1.0, 4.0, 0.25}, c[3] = {1.0, -2.0, 0.5};
    std::vector<double> g(3);
    for (std::size_t i = 0; i < 3; ++i) g[i] = a[i] * (theta[i] - c[i]);
    return g;
}

static void expect_follows_reference(const AdamConfig& c, int steps) {
    AdamOptimizer opt(3, c);
    RefState ref;
    std::vector<double> theta{3.0, 1.0, -1.0}, want{3.0, 1.0, -1.0};
    for (int k = 0; k < steps; ++k) {
        opt.step(theta, bowl_grad(theta));
        ref_step(c, ref, want, bowl_grad(want));
        for (std::size_t i = 0; i < 3; ++i) {
            CHECK_NEAR(theta[i], want[i], 1e-9);
            CHECK_NEAR(opt.first_moment()[i], ref.m[i], 1e-9);
            CHECK_NEAR(opt.second_moment()[i], ref.v[i], 1e-9);
        }
    }
    CHECK_EQ(opt.steps(), std::size_t(steps));
}

TEST(first_step_size_does_not_depend_on_gradient_scale) {
    AdamConfig c;
    c.lr = 0.01;
    AdamOptimizer opt(3, c);
    std::vector<double> theta{0.0, 0.0, 0.0};
    opt.step(theta, {1e-3, 250.0, -7.0});
    CHECK_NEAR(theta[0], -0.01 * 1e-3 / (1e-3 + 1e-8), 1e-10);
    CHECK_NEAR(theta[1], -0.01 * 250.0 / (250.0 + 1e-8), 1e-10);
    CHECK_NEAR(theta[2], 0.01 * 7.0 / (7.0 + 1e-8), 1e-10);
}

TEST(plain_adam_follows_reference) {
    AdamConfig c;
    c.lr = 0.05;
    expect_follows_reference(c, 60);
}

TEST(constant_gradient_with_other_betas) {
    AdamConfig c;
    c.lr = 0.1;
    c.beta1 = 0.5;
    c.beta2 = 0.9;
    AdamOptimizer opt(2, c);
    std::vector<double> theta{0.0, 0.0};
    for (int k = 0; k < 3; ++k) opt.step(theta, {2.0, -0.5});
    CHECK_NEAR(theta[0], -0.3 * 2.0 / (2.0 + 1e-8), 1e-10);
    CHECK_NEAR(theta[1], 0.3 * 0.5 / (0.5 + 1e-8), 1e-10);
    CHECK_NEAR(opt.first_moment()[0], 2.0 * 0.875, 1e-12);
    CHECK_NEAR(opt.second_moment()[1], 0.25 * 0.271, 1e-12);
}

TEST(coupled_decay_is_added_after_clipping) {
    AdamConfig c;
    c.weight_decay = 0.5;
    c.clip_norm = 1.0;
    AdamOptimizer opt(2, c);
    std::vector<double> theta{4.0, -2.0};
    opt.step(theta, {30.0, 40.0});
    CHECK_NEAR(opt.last_grad_norm(), 50.0, 1e-12);
    CHECK_NEAR(opt.first_moment()[0], 0.26, 1e-12);
    CHECK_NEAR(opt.first_moment()[1], -0.02, 1e-12);
    CHECK_NEAR(opt.second_moment()[0], 0.00676, 1e-12);
    CHECK_NEAR(opt.second_moment()[1], 0.00004, 1e-12);
    AdamConfig quiet;
    quiet.weight_decay = 0.5;
    AdamOptimizer other(2, quiet);
    std::vector<double> phi{2.0, 0.0};
    CHECK_EQ(other.last_grad_norm(), 0.0);
    other.step(phi, {3.0, 4.0});
    CHECK_NEAR(other.last_grad_norm(), 5.0, 1e-12);
    CHECK_NEAR(other.first_moment()[0], 0.4, 1e-12);
}

TEST(decoupled_step_uses_the_old_parameters) {
    AdamConfig c;
    c.lr = 0.1;
    c.weight_decay = 0.5;
    c.decoupled = true;
    AdamOptimizer opt(1, c);
    std::vector<double> theta{2.0};
    opt.step(theta, {1.0});
    CHECK_NEAR(theta[0], 2.0 - 0.1 * 1.0 / (1.0 + 1e-8) - 0.1, 1e-12);
    CHECK_NEAR(opt.first_moment()[0], 0.1, 1e-12);
    CHECK_NEAR(opt.second_moment()[0], 0.001, 1e-12);
}

TEST(adamw_with_clipping_follows_reference) {
    AdamConfig c;
    c.lr = 0.05;
    c.weight_decay = 0.1;
    c.decoupled = true;
    c.clip_norm = 0.8;
    expect_follows_reference(c, 40);
}

TEST(adam_l2_with_clipping_follows_reference) {
    AdamConfig c;
    c.lr = 0.05;
    c.weight_decay = 0.3;
    c.clip_norm = 0.8;
    c.beta1 = 0.8;
    c.beta2 = 0.95;
    expect_follows_reference(c, 40);
}

TEST(clipping_uses_the_global_norm) {
    AdamConfig c;
    c.clip_norm = 6.5;
    AdamOptimizer opt(3, c);
    std::vector<double> theta{0.0, 0.0, 0.0};
    opt.step(theta, {3.0, 4.0, 12.0});
    CHECK_NEAR(opt.last_grad_norm(), 13.0, 1e-12);
    CHECK_NEAR(opt.first_moment()[0], 0.15, 1e-12);
    CHECK_NEAR(opt.first_moment()[1], 0.2, 1e-12);
    CHECK_NEAR(opt.first_moment()[2], 0.6, 1e-12);
    AdamConfig edge;
    edge.clip_norm = 5.0;
    AdamOptimizer at_limit(2, edge);
    std::vector<double> phi{0.0, 0.0};
    at_limit.step(phi, {3.0, 4.0});
    CHECK_NEAR(at_limit.first_moment()[0], 0.3, 1e-12);
    CHECK_NEAR(at_limit.first_moment()[1], 0.4, 1e-12);
}

static int rejected(const AdamConfig& c) {
    try {
        AdamOptimizer opt(2, c);
    } catch (const std::invalid_argument&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(rejects_bad_settings_and_sizes) {
    int n = 0;
    AdamConfig c;
    c.lr = 0.0;
    n += rejected(c);
    c = AdamConfig{};
    c.lr = -0.1;
    n += rejected(c);
    c = AdamConfig{};
    c.beta1 = 1.0;
    n += rejected(c);
    c = AdamConfig{};
    c.beta1 = -0.1;
    n += rejected(c);
    c = AdamConfig{};
    c.beta2 = 1.0;
    n += rejected(c);
    c = AdamConfig{};
    c.eps = 0.0;
    n += rejected(c);
    c = AdamConfig{};
    c.weight_decay = -1e-3;
    n += rejected(c);
    c = AdamConfig{};
    c.clip_norm = -1.0;
    n += rejected(c);
    CHECK_EQ(n, 8);
    CHECK_EQ(rejected(AdamConfig{}), 0);
    AdamOptimizer opt(2, AdamConfig{});
    std::vector<double> two{1.0, 2.0}, three{1.0, 2.0, 3.0};
    int threw = 0;
    try {
        opt.step(three, {0.1, 0.2});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    try {
        opt.step(two, {0.1, 0.2, 0.3});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 2);
    CHECK_EQ(opt.steps(), std::size_t(0));
    CHECK_EQ(two[0], 1.0);
}

TEST_MAIN
