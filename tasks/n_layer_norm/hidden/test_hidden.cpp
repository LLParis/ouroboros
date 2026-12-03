#include <limits>
#include <stdexcept>

#include "mini_test.hpp"
#include "normlayer.hpp"

// The loss sum(dy * y) written out from the forward formulas, in extended precision.
static long double layer_loss(const Vec& x, const Vec& gain, const Vec& bias, double eps, const Vec& dy) {
    const long double n = static_cast<long double>(x.size());
    long double mu = 0.0L, var = 0.0L, loss = 0.0L;
    for (double v : x) mu += v;
    mu /= n;
    for (double v : x) var += (v - mu) * (v - mu);
    var /= n;
    const long double s = std::sqrt(var + eps);
    for (std::size_t i = 0; i < x.size(); ++i) loss += dy[i] * (gain[i] * (x[i] - mu) / s + bias[i]);
    return loss;
}

static long double rms_loss(const Vec& x, const Vec& gain, double eps, const Vec& dy) {
    long double ms = 0.0L, loss = 0.0L;
    for (double v : x) ms += static_cast<long double>(v) * v;
    ms /= static_cast<long double>(x.size());
    const long double r = std::sqrt(ms + eps);
    for (std::size_t i = 0; i < x.size(); ++i) loss += dy[i] * (gain[i] * x[i] / r);
    return loss;
}

// Central differences of loss(at) with respect to every entry of at.
template <class Loss>
static Vec numeric_grad(Loss loss, Vec at) {
    Vec g(at.size());
    for (std::size_t j = 0; j < at.size(); ++j) {
        const double keep = at[j];
        at[j] = keep + 1e-5;
        const double hi = at[j];
        const long double up = loss(at);
        at[j] = keep - 1e-5;
        const double lo = at[j];
        const long double down = loss(at);
        at[j] = keep;
        g[j] = static_cast<double>((up - down) / (static_cast<long double>(hi) - lo));
    }
    return g;
}

static void expect_close(const Vec& got, const Vec& want, double eps) {
    CHECK_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK_NEAR(got[i], want[i], eps);
}

TEST(layer_forward_eps_under_the_root) {
    const Vec x{1.0, 2.0, 3.0, 4.0}, gain{1.0, 2.0, 0.5, -1.0}, bias{0.1, 0.2, 0.3, 0.4};
    Vec y = layer_norm(x, gain, bias, 0.75);
    for (std::size_t i = 0; i < 4; ++i) CHECK_NEAR(y[i], gain[i] * (x[i] - 2.5) / std::sqrt(2.0) + bias[i], 1e-12);
    Vec w = layer_norm({-2.0, 2.0}, {1.0, 1.0}, {0.0, 0.0}, 5.0);
    CHECK_NEAR(w[0], -2.0 / 3.0, 1e-12);
    CHECK_NEAR(w[1], 2.0 / 3.0, 1e-12);
    Vec flat = layer_norm({7.0, 7.0, 7.0}, {3.0, 4.0, 5.0}, {0.5, -0.5, 0.25}, 1e-5);
    expect_close(flat, {0.5, -0.5, 0.25}, 1e-12);
}

TEST(rms_forward_eps_joins_the_mean_square) {
    Vec y = rms_norm({3.0, 4.0}, {2.0, 0.5}, 3.5);
    CHECK_NEAR(y[0], 1.5, 1e-12);
    CHECK_NEAR(y[1], 0.5, 1e-12);
    Vec z = rms_norm({1.0, -1.0, 1.0, -1.0}, {1.0, 2.0, 3.0, 4.0}, 3.0);
    expect_close(z, {0.5, -1.0, 1.5, -2.0}, 1e-12);
    Vec zero = rms_norm({0.0, 0.0, 0.0}, {1.0, 2.0, 3.0}, 4.0);
    expect_close(zero, {0.0, 0.0, 0.0}, 0.0);
}

TEST(layer_backward_matches_finite_differences) {
    const Vec x{0.8, -1.3, 2.1, 0.4, -0.6}, gain{1.2, -0.7, 0.5, 2.0, 1.0}, bias{0.1, -0.2, 0.3, 0.0, 0.5};
    const Vec dy{0.5, -1.5, 0.25, 1.0, -0.75};
    for (double eps : {0.05, 1e-5, 2.0}) {
        NormGrads g = layer_norm_backward(x, gain, eps, dy);
        expect_close(g.dx, numeric_grad([&](const Vec& z) { return layer_loss(z, gain, bias, eps, dy); }, x), 1e-7);
        expect_close(g.dgain, numeric_grad([&](const Vec& z) { return layer_loss(x, z, bias, eps, dy); }, gain), 1e-7);
        expect_close(g.dbias, numeric_grad([&](const Vec& z) { return layer_loss(x, gain, z, eps, dy); }, bias), 1e-7);
    }
}

TEST(layer_backward_with_a_gain_per_feature) {
    NormGrads g = layer_norm_backward({0.5, -1.0, 2.0}, {2.0, -1.0, 0.5}, 0.25, {1.0, 0.5, -2.0});
    CHECK_NEAR(g.dx[0], 1.38586973436717, 1e-10);
    CHECK_NEAR(g.dx[1], -0.665937404825781, 1e-10);
    CHECK_NEAR(g.dx[2], -0.719932329541385, 1e-10);
    CHECK_NEAR(g.dx[0] + g.dx[1] + g.dx[2], 0.0, 1e-12);
    NormGrads h = layer_norm_backward({3.0, 1.0, 4.0, 1.0, 5.0, 9.0}, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-3,
                                      {0.2, -0.1, 0.4, 0.3, -0.6, 0.1});
    double sum = 0.0;
    for (double v : h.dx) sum += v;
    CHECK_NEAR(sum, 0.0, 1e-12);
}

TEST(rms_backward_matches_finite_differences) {
    const Vec x{0.8, -1.3, 2.1, 0.4}, gain{1.2, -0.7, 0.5, 2.0}, dy{0.5, -1.5, 0.25, 1.0};
    for (double eps : {0.3, 1e-5, 4.0}) {
        NormGrads g = rms_norm_backward(x, gain, eps, dy);
        expect_close(g.dx, numeric_grad([&](const Vec& z) { return rms_loss(z, gain, eps, dy); }, x), 1e-7);
        expect_close(g.dgain, numeric_grad([&](const Vec& z) { return rms_loss(x, z, eps, dy); }, gain), 1e-7);
        CHECK(g.dbias.empty());
    }
}

TEST(rms_backward_at_zero_input) {
    NormGrads g = rms_norm_backward({0.0, 0.0, 0.0}, {1.0, 2.0, 3.0}, 0.25, {1.0, 1.0, -1.0});
    expect_close(g.dx, {2.0, 4.0, -6.0}, 1e-12);
    expect_close(g.dgain, {0.0, 0.0, 0.0}, 0.0);
}

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(degenerate_inputs_are_domain_errors) {
    int n = 0;
    n += throws<std::domain_error>([] { layer_norm({2.0, 2.0, 2.0}, {1.0, 1.0, 1.0}, {0.0, 0.0, 0.0}, 0.0); });
    n += throws<std::domain_error>([] { layer_norm({5.0}, {2.0}, {0.5}, 0.0); });
    n += throws<std::domain_error>([] { layer_norm_backward({2.0, 2.0}, {1.0, 1.0}, 0.0, {1.0, 1.0}); });
    n += throws<std::domain_error>([] { rms_norm({0.0, 0.0}, {1.0, 1.0}, 0.0); });
    n += throws<std::domain_error>([] { rms_norm_backward({0.0, 0.0}, {1.0, 1.0}, 0.0, {1.0, 1.0}); });
    CHECK_EQ(n, 5);
    Vec one = layer_norm({5.0}, {2.0}, {0.5}, 1e-3);
    CHECK_NEAR(one[0], 0.5, 1e-12);
    Vec single = rms_norm({-2.0}, {3.0}, 0.0);
    CHECK_NEAR(single[0], -3.0, 1e-12);
}

TEST(rejects_bad_sizes_and_eps) {
    const Vec x{1.0, 2.0, 3.0}, ok{1.0, 1.0, 1.0}, shorter{1.0, 1.0}, none;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += throws<std::invalid_argument>([&] { layer_norm(none, none, none, 0.1); });
    n += throws<std::invalid_argument>([&] { rms_norm(none, none, 0.1); });
    n += throws<std::invalid_argument>([&] { layer_norm_backward(none, none, 0.1, none); });
    n += throws<std::invalid_argument>([&] { rms_norm_backward(none, none, 0.1, none); });
    n += throws<std::invalid_argument>([&] { layer_norm(x, shorter, ok, 0.1); });
    n += throws<std::invalid_argument>([&] { layer_norm(x, ok, shorter, 0.1); });
    n += throws<std::invalid_argument>([&] { rms_norm(x, shorter, 0.1); });
    n += throws<std::invalid_argument>([&] { layer_norm_backward(x, ok, 0.1, shorter); });
    n += throws<std::invalid_argument>([&] { rms_norm_backward(x, shorter, 0.1, ok); });
    n += throws<std::invalid_argument>([&] { layer_norm(x, ok, ok, -1e-9); });
    n += throws<std::invalid_argument>([&] { rms_norm(x, ok, nan); });
    n += throws<std::invalid_argument>([&] { layer_norm_backward(x, ok, inf, ok); });
    n += throws<std::invalid_argument>([&] { rms_norm_backward(x, ok, -0.5, ok); });
    CHECK_EQ(n, 13);
}

TEST_MAIN
