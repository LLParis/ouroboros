#include "conv.hpp"
#include "loss.hpp"
#include "mini_test.hpp"
#include "net.hpp"
#include "pool.hpp"

static void fill(std::vector<double>& v, double phase) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = std::sin(1.7 * double(i) + phase) + 0.03 * double(i % 5);
}

// sum of forward(x) .* weight
static double conv_loss(const Conv2d& layer, const Tensor4& x, const Tensor4& weight) {
    const Tensor4 out = layer.forward(x);
    double sum = 0.0;
    for (std::size_t i = 0; i < out.v.size(); ++i) sum += out.v[i] * weight.v[i];
    return sum;
}

TEST(conv_centre_tap_with_padding_copies_the_image) {
    Conv2d layer(1, 1, 3, 1, 1);
    layer.w.at(0, 0, 1, 1) = 1.0;
    Tensor4 x(1, 1, 3, 3);
    fill(x.v, 0.2);
    Tensor4 out = layer.forward(x);
    CHECK_EQ(out.h, std::size_t(3));
    CHECK_EQ(out.w, std::size_t(3));
    for (std::size_t i = 0; i < 9; ++i) CHECK_NEAR(out.v[i], x.v[i], 1e-12);
}

TEST(conv_forward_values) {
    Conv2d layer(1, 1, 2, 1, 0);
    layer.w.v = {1.0, 2.0, 3.0, 4.0};
    layer.b[0] = 0.5;
    Tensor4 x(1, 1, 3, 3);
    x.v = {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0};
    Tensor4 out = layer.forward(x);
    CHECK_EQ(out.h, std::size_t(2));
    CHECK_NEAR(out.at(0, 0, 0, 0), 37.5, 1e-12);
    CHECK_NEAR(out.at(0, 0, 0, 1), 47.5, 1e-12);
    CHECK_NEAR(out.at(0, 0, 1, 1), 77.5, 1e-12);
}

TEST(conv_weight_gradient_without_padding) {
    Conv2d layer(1, 2, 2, 1, 0);
    fill(layer.w.v, 0.5);
    Tensor4 x(1, 1, 4, 4), weight(1, 2, 3, 3);
    fill(x.v, 1.1);
    fill(weight.v, 2.3);
    layer.backward(x, weight);
    for (std::size_t i = 0; i < layer.w.v.size(); ++i) {
        const double keep = layer.w.v[i];
        layer.w.v[i] = keep + 1e-5;
        const double up = conv_loss(layer, x, weight);
        layer.w.v[i] = keep - 1e-5;
        const double down = conv_loss(layer, x, weight);
        layer.w.v[i] = keep;
        CHECK_NEAR(layer.dw.v[i], (up - down) / 2e-5, 1e-7);
    }
}

TEST(conv_input_gradient_with_padding) {
    Conv2d layer(1, 1, 3, 1, 1);
    fill(layer.w.v, 0.5);
    Tensor4 x(1, 1, 4, 4), weight(1, 1, 4, 4);
    fill(x.v, 1.1);
    fill(weight.v, 2.3);
    const Tensor4 dx = layer.backward(x, weight);
    for (std::size_t i = 0; i < x.v.size(); ++i) {
        Tensor4 up = x, down = x;
        up.v[i] += 1e-5;
        down.v[i] -= 1e-5;
        CHECK_NEAR(dx.v[i], (conv_loss(layer, up, weight) - conv_loss(layer, down, weight)) / 2e-5, 1e-7);
    }
}

TEST(pool_picks_window_maxima) {
    Tensor4 x(1, 1, 4, 4);
    x.v = {1.0, 5.0, 2.0, 0.0, 3.0, 4.0, 7.0, 1.0, 9.0, 0.0, 1.0, 2.0, 0.5, 8.0, 3.0, 6.0};
    PoolResult r = max_pool(x, 2, 2);
    CHECK_EQ(r.out.h, std::size_t(2));
    CHECK_NEAR(r.out.at(0, 0, 0, 0), 5.0, 1e-12);
    CHECK_NEAR(r.out.at(0, 0, 0, 1), 7.0, 1e-12);
    CHECK_NEAR(r.out.at(0, 0, 1, 0), 9.0, 1e-12);
    CHECK_NEAR(r.out.at(0, 0, 1, 1), 6.0, 1e-12);
    CHECK_EQ(r.argmax[0], std::size_t(1));
    CHECK_EQ(r.argmax[3], std::size_t(15));
    Tensor4 dout(1, 1, 2, 2);
    dout.v = {1.0, 2.0, 3.0, 4.0};
    Tensor4 dx = max_pool_backward(x, r, dout);
    CHECK_NEAR(dx.v[1], 1.0, 1e-12);
    CHECK_NEAR(dx.v[6], 2.0, 1e-12);
    CHECK_NEAR(dx.v[0], 0.0, 1e-12);
}

TEST(pool_handles_each_channel) {
    Tensor4 x(1, 2, 2, 2);
    x.v = {1.0, 2.0, 3.0, 4.0, 8.0, 7.0, 6.0, 5.0};
    PoolResult r = max_pool(x, 2, 2);
    CHECK_NEAR(r.out.at(0, 0, 0, 0), 4.0, 1e-12);
    CHECK_NEAR(r.out.at(0, 1, 0, 0), 8.0, 1e-12);
    CHECK_EQ(r.argmax[1], std::size_t(4));
}

TEST(loss_of_uniform_logits) {
    LossResult l = smoothed_cross_entropy({0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 2, 4, {1, 3}, 0.0);
    CHECK_NEAR(l.loss, std::log(4.0), 1e-12);
    CHECK_NEAR(l.dlogits[0], 0.125, 1e-12);
    CHECK_NEAR(l.dlogits[1], -0.375, 1e-12);
    CHECK_NEAR(l.dlogits[7], -0.375, 1e-12);
}

TEST(loss_value_for_two_rows) {
    LossResult l = smoothed_cross_entropy({0.0, 1.0, 2.0, 0.0}, 2, 2, {1, 0}, 0.0);
    const double expect = (std::log1p(std::exp(-1.0)) + std::log1p(std::exp(-2.0))) / 2.0;
    CHECK_NEAR(l.loss, expect, 1e-12);
}

TEST(net_gradients_match_finite_differences) {
    Conv2d layer(1, 2, 3, 1, 1);
    fill(layer.w.v, 0.9);
    layer.b = {0.1, -0.2};
    TinyNet net(layer, 2, 2, 0.0);
    Tensor4 x(2, 1, 4, 4);
    fill(x.v, 0.3);
    const std::vector<std::size_t> labels{5, 2};
    Tensor4 dx;
    net.loss_and_gradients(x, labels, &dx);
    for (std::size_t i = 0; i < x.v.size(); ++i) {
        Tensor4 up = x, down = x;
        up.v[i] += 1e-5;
        down.v[i] -= 1e-5;
        CHECK_NEAR(dx.v[i], (net.loss(up, labels) - net.loss(down, labels)) / 2e-5, 1e-7);
    }
    for (std::size_t i = 0; i < net.conv.w.v.size(); ++i) {
        const double keep = net.conv.w.v[i];
        net.conv.w.v[i] = keep + 1e-5;
        const double up = net.loss(x, labels);
        net.conv.w.v[i] = keep - 1e-5;
        const double down = net.loss(x, labels);
        net.conv.w.v[i] = keep;
        CHECK_NEAR(net.conv.dw.v[i], (up - down) / 2e-5, 1e-7);
    }
}

TEST_MAIN
