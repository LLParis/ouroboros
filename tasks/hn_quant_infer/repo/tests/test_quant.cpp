#include "fixedpoint.hpp"
#include "mini_test.hpp"
#include "qbuild.hpp"
#include "qlinear.hpp"
#include "qmodel.hpp"

static QLinear one_channel(std::vector<std::int8_t> w, std::int32_t bias, double m) {
    QLinear l;
    l.in = w.size();
    l.out = 1;
    l.w = std::move(w);
    l.bias = {bias};
    l.mult = {quantize_multiplier(m)};
    return l;
}

TEST(multiplier_of_simple_values) {
    QMult half = quantize_multiplier(0.5);
    CHECK_EQ(half.q, std::int32_t(1) << 30);
    CHECK_EQ(half.shift, 0);
    QMult three_quarters = quantize_multiplier(0.75);
    CHECK_EQ(three_quarters.q, 0x60000000);
    CHECK_EQ(three_quarters.shift, 0);
    QMult one = quantize_multiplier(1.0);
    CHECK_EQ(one.q, std::int32_t(1) << 30);
    CHECK_EQ(one.shift, 1);
    CHECK_EQ(quantize_multiplier(0.125).shift, -2);
}

TEST(rescale_by_simple_multipliers) {
    CHECK_EQ(rescale(10, quantize_multiplier(0.5)), 5);
    CHECK_EQ(rescale(7, quantize_multiplier(0.5)), 4);
    CHECK_EQ(rescale(100, quantize_multiplier(0.25)), 25);
    CHECK_EQ(rescale(1000, quantize_multiplier(0.001)), 1);
    CHECK_EQ(rescale(3, quantize_multiplier(2.0)), 6);
    CHECK_EQ(rescale(-100, quantize_multiplier(0.25)), -25);
}

TEST(layer_without_zero_points) {
    QLinear l = one_channel({2, -3, 4}, 10, 0.5);
    std::vector<std::int8_t> y = qlinear_forward(l, {10, 20, 30, 1, 1, 1});
    CHECK_EQ(y.size(), std::size_t(2));
    CHECK_EQ(int(y[0]), 45);
    CHECK_EQ(int(y[1]), 7);
}

TEST(layer_uses_both_zero_points) {
    QLinear l = one_channel({2, -3, 4}, 10, 0.5);
    l.in_zero = -5;
    l.out_zero = 3;
    std::vector<std::int8_t> y = qlinear_forward(l, {5, 15, 25});
    CHECK_EQ(int(y[0]), 48);
}

TEST(layer_limits_the_final_code) {
    QLinear l = one_channel({100}, 0, 0.5);
    l.out_zero = -128;
    l.act_min = -128;
    CHECK_EQ(int(qlinear_forward(l, {-100})[0]), -128);
    CHECK_EQ(int(qlinear_forward(l, {100})[0]), 127);
    CHECK_EQ(int(qlinear_forward(l, {2})[0]), -28);
}

TEST(activation_codes_on_the_grid) {
    const ActQuant q{0.25, -10};
    CHECK_EQ(int(quantize_value(0.0, q)), -10);
    CHECK_EQ(int(quantize_value(1.5, q)), -4);
    CHECK_EQ(int(quantize_value(-2.0, q)), -18);
    CHECK_NEAR(dequantize_value(-4, q), 1.5, 1e-12);
}

TEST(build_one_channel) {
    FloatLinear f{2, 1, {0.25, -1.0}, {0.25}};
    QLinear l = build_qlinear(f, {0.25, 0}, {0.5, -128}, true);
    CHECK_EQ(int(l.w[0]), 32);
    CHECK_EQ(int(l.w[1]), -127);
    CHECK_EQ(l.bias[0], 127);
    CHECK_EQ(l.act_min, -128);
    CHECK_EQ(l.out_zero, -128);
    const double m = double(l.mult[0].q) * std::ldexp(1.0, l.mult[0].shift - 31);
    CHECK_NEAR(m, 0.25 / 127.0 / 0.5, 1e-11);
}

TEST(integer_network_tracks_the_float_network) {
    FloatLinear f1{2, 2, {1.0, -0.5, 0.25, 1.0}, {0.5, -0.25}};
    FloatLinear f2{2, 1, {1.0, -1.0}, {0.125}};
    const ActQuant in_q{0.0625, 0}, hid_q{0.03125, -128}, out_q{0.0625, 0};
    QuantMlp model = build_mlp(f1, f2, in_q, hid_q, out_q);
    const std::vector<double> x{1.0, 2.0, -3.0, 0.5, 4.0, -1.5, 0.0, 0.0};
    const std::vector<double> got = run_mlp(model, x), want = run_float(f1, f2, x);
    CHECK_EQ(got.size(), std::size_t(4));
    for (std::size_t i = 0; i < 4; ++i) CHECK_NEAR(got[i], want[i], 0.2);
}

TEST_MAIN
