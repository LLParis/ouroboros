#include <limits>
#include <stdexcept>

#include "fixedpoint.hpp"
#include "mini_test.hpp"
#include "qbuild.hpp"
#include "qlinear.hpp"
#include "qmodel.hpp"

static const std::int32_t kMax = std::numeric_limits<std::int32_t>::max();
static const std::int32_t kMin = std::numeric_limits<std::int32_t>::min();

// Nearest integer (half away from zero) to num / 2^s, by division of magnitudes.
static long long exact_scaled(long long x, long long q, int s) {
    const __int128 prod = static_cast<__int128>(x) * q;
    const __int128 den = static_cast<__int128>(1) << s;
    __int128 mag = prod < 0 ? -prod : prod;
    __int128 whole = mag / den;
    if (2 * (mag % den) >= den) ++whole;
    if (prod < 0) whole = -whole;
    if (whole > kMax) return kMax;
    if (whole < kMin) return kMin;
    return static_cast<long long>(whole);
}

static long long away(double v) { return static_cast<long long>(v < 0.0 ? -std::floor(-v + 0.5) : std::floor(v + 0.5)); }

// The integer network of the headers, rebuilt from the float layers.
static std::vector<int> reference_layer(const FloatLinear& f, ActQuant in, ActQuant out, bool relu, const std::vector<int>& x) {
    const std::size_t rows = x.size() / f.in;
    std::vector<int> y(rows * f.out);
    for (std::size_t c = 0; c < f.out; ++c) {
        double peak = 0.0;
        for (std::size_t k = 0; k < f.in; ++k) peak = std::fmax(peak, std::fabs(f.w[c * f.in + k]));
        const double s = peak > 0.0 ? peak / 127.0 : 1.0;
        const double m = (in.scale * s) / out.scale;
        int e = 0;
        long long q = away(std::frexp(m, &e) * 2147483648.0);
        if (q == 2147483648LL) {
            q = 1073741824LL;
            ++e;
        }
        const long long bias = away(f.b[c] / (in.scale * s));
        for (std::size_t r = 0; r < rows; ++r) {
            long long acc = bias;
            for (std::size_t k = 0; k < f.in; ++k) acc += (x[r * f.in + k] - in.zero) * away(f.w[c * f.in + k] / s);
            long long code = out.zero + exact_scaled(acc, q, 31 - e);
            const long long lo = relu ? out.zero : -128;
            code = code < lo ? lo : (code > 127 ? 127 : code);
            y[r * f.out + c] = static_cast<int>(code);
        }
    }
    return y;
}

static FloatLinear wavy(std::size_t in, std::size_t out, double phase) {
    FloatLinear f{in, out, std::vector<double>(in * out), std::vector<double>(out)};
    for (std::size_t c = 0; c < out; ++c) {
        for (std::size_t k = 0; k < in; ++k) f.w[c * in + k] = (0.1 + 0.12 * double(c)) * std::sin(1.3 * double(c * in + k) + phase);
        f.b[c] = 0.3 * std::cos(2.1 * double(c) + phase);
    }
    return f;
}

TEST(multiplier_is_normalized_and_accurate) {
    for (double m : {0.3, 0.999, 1.0, 1.5, 7.25, 1e-3, 3.7e-7, 123.456, 0.5, 0.0078125}) {
        const QMult f = quantize_multiplier(m);
        CHECK(f.q >= (std::int32_t(1) << 30));
        const double value = std::ldexp(double(f.q), f.shift - 31);
        CHECK(std::fabs(value - m) <= m * std::ldexp(1.0, -31));
    }
    const QMult zero = quantize_multiplier(0.0);
    CHECK_EQ(zero.q, 0);
    CHECK_EQ(zero.shift, 0);
    CHECK_EQ(quantize_multiplier(0.3).q, 1288490189);
    CHECK_EQ(quantize_multiplier(0.3).shift, -1);
}

TEST(multiplier_just_below_a_power_of_two) {
    const QMult a = quantize_multiplier(1.0 - std::ldexp(1.0, -40));
    CHECK_EQ(a.q, std::int32_t(1) << 30);
    CHECK_EQ(a.shift, 1);
    const QMult b = quantize_multiplier(0.25 - std::ldexp(1.0, -45));
    CHECK_EQ(b.q, std::int32_t(1) << 30);
    CHECK_EQ(b.shift, -1);
    CHECK_EQ(rescale(1000, a), 1000);
}

TEST(rescale_ties_go_away_from_zero) {
    const QMult half = quantize_multiplier(0.5);
    CHECK_EQ(rescale(-7, half), -4);
    CHECK_EQ(rescale(-5, half), -3);
    CHECK_EQ(rescale(-1, half), -1);
    CHECK_EQ(rescale(1, half), 1);
    CHECK_EQ(rescale(5, half), 3);
    const QMult quarter = quantize_multiplier(0.25);
    CHECK_EQ(rescale(-2, quarter), -1);
    CHECK_EQ(rescale(-1, quarter), 0);
    CHECK_EQ(rescale(-6, quarter), -2);
}

TEST(rescale_matches_exact_arithmetic) {
    for (double m : {0.3, 0.0007, 0.999999, 1.75, 37.5, 0.5, 0.0123}) {
        const QMult f = quantize_multiplier(m);
        long long x = -2147483648LL;
        for (int step = 0; step < 4000; ++step) {
            CHECK_EQ(static_cast<long long>(rescale(x, f)), exact_scaled(x, f.q, 31 - f.shift));
            x += 1073741 + step % 7;
        }
        for (long long small = -40; small <= 40; ++small) {
            CHECK_EQ(static_cast<long long>(rescale(small, f)), exact_scaled(small, f.q, 31 - f.shift));
        }
    }
}

TEST(rescale_saturates_instead_of_wrapping) {
    CHECK_EQ(rescale(2147483647LL, quantize_multiplier(4.0)), kMax);
    CHECK_EQ(rescale(-2147483647LL, quantize_multiplier(4.0)), kMin);
    CHECK_EQ(rescale(1LL << 40, quantize_multiplier(0.5)), kMax);
    CHECK_EQ(rescale(-(1LL << 40), quantize_multiplier(0.5)), kMin);
    CHECK_EQ(rescale(1LL << 40, quantize_multiplier(std::ldexp(1.0, -20))), 1 << 20);
    CHECK_EQ(rescale(3, QMult{std::int32_t(1) << 30, 30}), 3 << 29);
    CHECK_EQ(rescale(9, QMult{std::int32_t(1) << 30, 30}), kMax);
}

template <class Fn>
static int rejects(Fn fn) {
    try {
        fn();
    } catch (const std::invalid_argument&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(fixed_point_argument_checks_and_rounding) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    n += rejects([&] { quantize_multiplier(-0.5); });
    n += rejects([&] { quantize_multiplier(nan); });
    n += rejects([&] { quantize_multiplier(inf); });
    n += rejects([&] { rescale(1, QMult{1 << 30, 31}); });
    n += rejects([&] { rescale(1, QMult{1 << 30, -32}); });
    n += rejects([&] { round_to_int32(nan); });
    CHECK_EQ(n, 6);
    CHECK_EQ(round_to_int32(2.5), 3);
    CHECK_EQ(round_to_int32(-2.5), -3);
    CHECK_EQ(round_to_int32(-0.4), 0);
    CHECK_EQ(round_to_int32(1e12), kMax);
    CHECK_EQ(round_to_int32(-inf), kMin);
    CHECK_EQ(rescale(5, QMult{std::int32_t(1) << 30, -31}), 0);
}

TEST(layer_channels_use_their_own_multiplier) {
    QLinear l;
    l.in = 1;
    l.out = 3;
    l.w = {10, 10, 10};
    l.bias = {0, 0, 0};
    l.mult = {quantize_multiplier(0.5), quantize_multiplier(0.25), quantize_multiplier(2.0)};
    std::vector<std::int8_t> y = qlinear_forward(l, {4, -6});
    CHECK_EQ(int(y[0]), 20);
    CHECK_EQ(int(y[1]), 10);
    CHECK_EQ(int(y[2]), 80);
    CHECK_EQ(int(y[3]), -30);
    CHECK_EQ(int(y[4]), -15);
    CHECK_EQ(int(y[5]), -120);
}

TEST(layer_rows_zero_points_and_limits) {
    QLinear l;
    l.in = 2;
    l.out = 2;
    l.w = {3, -2, 127, 127};
    l.bias = {7, -1000};
    l.mult = {quantize_multiplier(0.5), quantize_multiplier(0.01)};
    l.in_zero = 100;
    l.out_zero = -20;
    l.act_min = -20;
    std::vector<std::int8_t> y = qlinear_forward(l, {110, 90, -128, 127, 100, 100});
    CHECK_EQ(int(y[0]), 9);
    CHECK_EQ(int(y[1]), -20);
    CHECK_EQ(int(y[2]), -20);
    CHECK_EQ(int(y[3]), -20);
    CHECK_EQ(int(y[4]), -16);
    CHECK_EQ(int(y[5]), -20);
    l.act_min = -128;
    CHECK_EQ(int(qlinear_forward(l, {-128, 127})[0]), -128);
    CHECK_EQ(int(qlinear_forward(l, {100, 127})[1]), 4);
}

TEST(build_gives_a_zero_row_scale_one) {
    FloatLinear f{2, 2, {0.0, 0.0, 0.5, -0.2}, {3.0, -1.0}};
    const ActQuant in{0.5, 4}, out{0.25, -100};
    QLinear l = build_qlinear(f, in, out, false);
    CHECK_EQ(int(l.w[0]), 0);
    CHECK_EQ(int(l.w[1]), 0);
    CHECK_EQ(l.bias[0], 6);
    CHECK_EQ(l.mult[0].q, std::int32_t(1) << 30);
    CHECK_EQ(l.mult[0].shift, 2);
    std::vector<std::int8_t> y = qlinear_forward(l, {50, -50});
    CHECK_EQ(int(y[0]), -88);
    CHECK_EQ(int(l.w[2]), 127);
    CHECK_EQ(int(l.w[3]), -51);
    CHECK_EQ(l.act_min, -128);
}

TEST(activation_codes_round_to_nearest_and_saturate) {
    const ActQuant q{0.25, 3};
    CHECK_EQ(int(quantize_value(0.3, q)), 4);
    CHECK_EQ(int(quantize_value(0.4, q)), 5);
    CHECK_EQ(int(quantize_value(-0.4, q)), 1);
    CHECK_EQ(int(quantize_value(0.375, q)), 5);
    CHECK_EQ(int(quantize_value(-0.375, q)), 1);
    CHECK_EQ(int(quantize_value(-0.1, q)), 3);
    CHECK_EQ(int(quantize_value(1000.0, q)), 127);
    CHECK_EQ(int(quantize_value(-1000.0, q)), -128);
    CHECK_NEAR(dequantize_value(-128, q), -32.75, 1e-12);
    CHECK_EQ(rejects([&] { quantize_value(1.0, ActQuant{0.0, 0}); }) + rejects([&] { quantize_value(1.0, ActQuant{1.0, 200}); }), 2);
}

TEST(build_rounds_bias_and_weights_away_from_zero) {
    FloatLinear f{2, 1, {1.27, -0.635}, {-0.0125}};
    QLinear l = build_qlinear(f, {0.5, 0}, {1.0, 0}, true);
    CHECK_EQ(int(l.w[0]), 127);
    CHECK_EQ(int(l.w[1]), away(-0.635 / (1.27 / 127.0)));
    CHECK_EQ(l.bias[0], static_cast<std::int32_t>(away(-0.0125 / (0.5 * (1.27 / 127.0)))));
    CHECK_EQ(l.act_min, 0);
    FloatLinear g{1, 1, {127.0}, {2.5}};
    QLinear h = build_qlinear(g, {1.0, 0}, {1.0, 0}, false);
    CHECK_EQ(h.bias[0], 3);
    g.b[0] = -2.5;
    CHECK_EQ(build_qlinear(g, {1.0, 0}, {1.0, 0}, false).bias[0], -3);
}

TEST(network_matches_the_integer_reference_exactly) {
    const FloatLinear f1 = wavy(5, 4, 0.3), f2 = wavy(4, 3, 1.1);
    const ActQuant in_q{0.02, 7}, hid_q{0.011, -128}, out_q{0.009, -15};
    const QuantMlp model = build_mlp(f1, f2, in_q, hid_q, out_q);
    std::vector<double> x(5 * 40);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 2.6 * std::sin(0.77 * double(i) + 0.1);
    std::vector<int> codes(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        const long long c = away(x[i] / in_q.scale) + in_q.zero;
        codes[i] = static_cast<int>(c < -128 ? -128 : (c > 127 ? 127 : c));
    }
    const std::vector<int> want = reference_layer(f2, hid_q, out_q, false, reference_layer(f1, in_q, hid_q, true, codes));
    const std::vector<double> got = run_mlp(model, x);
    CHECK_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK_NEAR(got[i], out_q.scale * (want[i] - out_q.zero), 1e-12);
}

TEST(network_stays_close_to_the_float_network) {
    const FloatLinear f1 = wavy(5, 4, 0.3), f2 = wavy(4, 3, 1.1);
    const ActQuant in_q{0.02, 7}, hid_q{0.011, -128}, out_q{0.009, -15};
    const QuantMlp model = build_mlp(f1, f2, in_q, hid_q, out_q);
    std::vector<double> x(5 * 40);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 1.2 * std::sin(0.77 * double(i) + 0.1);
    const std::vector<double> got = run_mlp(model, x), want = run_float(f1, f2, x);
    double worst = 0.0;
    for (std::size_t i = 0; i < want.size(); ++i) {
        if (std::fabs(want[i]) < 0.9) worst = std::fmax(worst, std::fabs(got[i] - want[i]));
    }
    CHECK(worst < 0.08);
}

TEST(layer_and_build_argument_checks) {
    QLinear l;
    l.in = 2;
    l.out = 1;
    l.w = {1, 1};
    l.bias = {0};
    l.mult = {quantize_multiplier(1.0)};
    int n = 0;
    n += rejects([&] { qlinear_forward(l, {1, 2, 3}); });
    QLinear bad = l;
    bad.w = {1};
    n += rejects([&] { qlinear_forward(bad, {1, 2}); });
    bad = l;
    bad.mult.clear();
    n += rejects([&] { qlinear_forward(bad, {1, 2}); });
    bad = l;
    bad.act_min = 5;
    bad.act_max = 4;
    n += rejects([&] { qlinear_forward(bad, {1, 2}); });
    FloatLinear f{2, 1, {1.0}, {0.0}};
    n += rejects([&] { build_qlinear(f, {1.0, 0}, {1.0, 0}, false); });
    f.w = {1.0, 2.0};
    n += rejects([&] { build_qlinear(f, {0.0, 0}, {1.0, 0}, false); });
    n += rejects([&] { build_qlinear(f, {1.0, 0}, {1.0, -129}, false); });
    CHECK_EQ(n, 7);
}

TEST_MAIN
