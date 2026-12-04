#include <stdexcept>

#include "conv.hpp"
#include "loss.hpp"
#include "mini_test.hpp"
#include "net.hpp"
#include "pool.hpp"

static void fill(std::vector<double>& v, double phase) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = std::sin(1.7 * double(i) + phase) + 0.03 * double(i % 5);
}

// Convolution through an explicitly zero-padded copy of the input.
static Tensor4 reference_conv(const Conv2d& l, const Tensor4& x) {
    const std::size_t k = l.w.h, p = l.pad, s = l.stride;
    Tensor4 padded(x.n, x.c, x.h + 2 * p, x.w + 2 * p);
    for (std::size_t n = 0; n < x.n; ++n)
        for (std::size_t c = 0; c < x.c; ++c)
            for (std::size_t y = 0; y < x.h; ++y)
                for (std::size_t xx = 0; xx < x.w; ++xx) padded.at(n, c, y + p, xx + p) = x.at(n, c, y, xx);
    Tensor4 out(x.n, l.w.n, (padded.h - k) / s + 1, (padded.w - k) / s + 1);
    for (std::size_t n = 0; n < x.n; ++n)
        for (std::size_t o = 0; o < l.w.n; ++o)
            for (std::size_t i = 0; i < out.h; ++i)
                for (std::size_t j = 0; j < out.w; ++j) {
                    double acc = l.b[o];
                    for (std::size_t c = 0; c < x.c; ++c)
                        for (std::size_t a = 0; a < k; ++a)
                            for (std::size_t e = 0; e < k; ++e) acc += padded.at(n, c, i * s + a, j * s + e) * l.w.at(o, c, a, e);
                    out.at(n, o, i, j) = acc;
                }
    return out;
}

template <class Loss>
static double numeric(double* slot, Loss loss) {
    const double keep = *slot;
    *slot = keep + 1e-5;
    const double up = loss();
    *slot = keep - 1e-5;
    const double down = loss();
    *slot = keep;
    return (up - down) / 2e-5;
}

static Conv2d seeded(std::size_t in, std::size_t out, std::size_t k, std::size_t stride, std::size_t pad) {
    Conv2d l(in, out, k, stride, pad);
    fill(l.w.v, 0.5);
    for (std::size_t o = 0; o < out; ++o) l.b[o] = 0.1 * double(o) - 0.15;
    return l;
}

static void check_conv_gradients(Conv2d layer, std::size_t n, std::size_t h, std::size_t w) {
    Tensor4 x(n, layer.w.c, h, w);
    fill(x.v, 1.1);
    Tensor4 weight = reference_conv(layer, x);
    fill(weight.v, 2.3);
    auto loss = [&] {
        const Tensor4 out = reference_conv(layer, x);
        double sum = 0.0;
        for (std::size_t i = 0; i < out.v.size(); ++i) sum += out.v[i] * weight.v[i];
        return sum;
    };
    const Tensor4 dx = layer.backward(x, weight);
    for (std::size_t i = 0; i < x.v.size(); ++i) CHECK_NEAR(dx.v[i], numeric(&x.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < layer.w.v.size(); ++i) CHECK_NEAR(layer.dw.v[i], numeric(&layer.w.v[i], loss), 1e-7);
    for (std::size_t o = 0; o < layer.b.size(); ++o) CHECK_NEAR(layer.db[o], numeric(&layer.b[o], loss), 1e-7);
}

TEST(conv_rectangular_images_keep_their_own_width) {
    Conv2d layer = seeded(1, 1, 3, 1, 0);
    Tensor4 x(1, 1, 4, 7);
    fill(x.v, 0.4);
    Tensor4 out = layer.forward(x);
    CHECK_EQ(out.h, std::size_t(2));
    CHECK_EQ(out.w, std::size_t(5));
    const Tensor4 want = reference_conv(layer, x);
    for (std::size_t i = 0; i < want.v.size(); ++i) CHECK_NEAR(out.v[i], want.v[i], 1e-11);
    Tensor4 tall(2, 1, 8, 3);
    fill(tall.v, 0.9);
    Tensor4 t = layer.forward(tall);
    CHECK_EQ(t.h, std::size_t(6));
    CHECK_EQ(t.w, std::size_t(1));
}

TEST(conv_forward_matches_reference) {
    for (std::size_t stride : {1u, 2u, 3u}) {
        for (std::size_t pad : {0u, 1u, 2u}) {
            Conv2d layer = seeded(3, 2, 3, stride, pad);
            Tensor4 x(2, 3, 6, 5);
            fill(x.v, 0.1 * double(stride + pad));
            const Tensor4 out = layer.forward(x), want = reference_conv(layer, x);
            CHECK(out.same_shape(want));
            for (std::size_t i = 0; i < want.v.size(); ++i) CHECK_NEAR(out.v[i], want.v[i], 1e-11);
        }
    }
}

TEST(conv_gradients_with_stride_two) {
    check_conv_gradients(seeded(1, 1, 2, 2, 0), 1, 4, 4);
    check_conv_gradients(seeded(2, 2, 3, 2, 1), 1, 5, 5);
}

TEST(conv_gradients_rectangular_batch) {
    check_conv_gradients(seeded(2, 3, 3, 1, 1), 2, 3, 5);
    check_conv_gradients(seeded(1, 2, 2, 3, 2), 2, 6, 4);
}

TEST(conv_gradients_accumulate_until_zero_grad) {
    Conv2d layer = seeded(1, 1, 2, 1, 0);
    Tensor4 x(1, 1, 2, 2), dout(1, 1, 1, 1);
    x.v = {1.0, 2.0, 3.0, 4.0};
    dout.v = {2.0};
    layer.backward(x, dout);
    layer.backward(x, dout);
    CHECK_NEAR(layer.dw.v[0], 4.0, 1e-12);
    CHECK_NEAR(layer.dw.v[3], 16.0, 1e-12);
    CHECK_NEAR(layer.db[0], 4.0, 1e-12);
    layer.zero_grad();
    CHECK_EQ(layer.dw.v[3], 0.0);
    CHECK_EQ(layer.db[0], 0.0);
}

TEST(pool_ties_select_the_first_element) {
    Tensor4 x(1, 1, 2, 4);
    x.v = {3.0, 3.0, 1.0, 5.0, 3.0, 2.0, 5.0, 5.0};
    PoolResult r = max_pool(x, 2, 2);
    CHECK_EQ(r.argmax[0], std::size_t(0));
    CHECK_EQ(r.argmax[1], std::size_t(3));
    Tensor4 dout(1, 1, 1, 2);
    dout.v = {1.5, -2.0};
    Tensor4 dx = max_pool_backward(x, r, dout);
    CHECK_NEAR(dx.v[0], 1.5, 1e-12);
    CHECK_NEAR(dx.v[3], -2.0, 1e-12);
    CHECK_NEAR(dx.v[1] + dx.v[4] + dx.v[6] + dx.v[7], 0.0, 1e-12);
    Tensor4 flat(2, 2, 3, 3);
    PoolResult z = max_pool(flat, 3, 1);
    for (std::size_t s = 0; s < 4; ++s) CHECK_EQ(z.argmax[s], s * 9);
}

TEST(pool_overlapping_windows_add_their_gradients) {
    Tensor4 x(1, 1, 4, 4);
    for (std::size_t i = 0; i < 16; ++i) x.v[i] = 0.01 * double(i);
    x.at(0, 0, 1, 2) = 9.0;
    PoolResult r = max_pool(x, 3, 1);
    CHECK_EQ(r.out.h, std::size_t(2));
    CHECK_EQ(r.out.w, std::size_t(2));
    for (std::size_t s = 0; s < 4; ++s) CHECK_EQ(r.argmax[s], std::size_t(6));
    Tensor4 dout(1, 1, 2, 2);
    dout.v = {1.0, 2.0, 3.0, 4.0};
    Tensor4 dx = max_pool_backward(x, r, dout);
    CHECK_NEAR(dx.v[6], 10.0, 1e-12);
    double total = 0.0;
    for (double g : dx.v) total += g;
    CHECK_NEAR(total, 10.0, 1e-12);
}

TEST(pool_gaps_and_rectangles) {
    Tensor4 x(1, 2, 5, 7);
    for (std::size_t i = 0; i < x.v.size(); ++i) x.v[i] = double((i * 37) % 71);
    PoolResult r = max_pool(x, 2, 3);
    CHECK_EQ(r.out.h, std::size_t(2));
    CHECK_EQ(r.out.w, std::size_t(2));
    for (std::size_t c = 0; c < 2; ++c) {
        for (std::size_t i = 0; i < 2; ++i) {
            for (std::size_t j = 0; j < 2; ++j) {
                double best = -1.0;
                for (std::size_t a = 0; a < 2; ++a)
                    for (std::size_t e = 0; e < 2; ++e) best = std::fmax(best, x.at(0, c, 3 * i + a, 3 * j + e));
                CHECK_NEAR(r.out.at(0, c, i, j), best, 1e-12);
                CHECK_NEAR(x.v[r.argmax[r.out.flat(0, c, i, j)]], best, 1e-12);
            }
        }
    }
}

TEST(loss_stays_finite_for_huge_logits) {
    LossResult l = smoothed_cross_entropy({3000.0, 3001.0, 2999.0, -4000.0, 0.0, -4000.0}, 2, 3, {1, 0}, 0.0);
    const double t = 1.0 + std::exp(1.0) + std::exp(-1.0);
    CHECK_NEAR(l.loss, (std::log(t) - 1.0 + 4000.0) / 2.0, 1e-9);
    CHECK_NEAR(l.dlogits[0], 0.5 / t, 1e-12);
    CHECK_NEAR(l.dlogits[1], 0.5 * (std::exp(1.0) / t - 1.0), 1e-12);
    CHECK_NEAR(l.dlogits[3], -0.5, 1e-12);
    CHECK_NEAR(l.dlogits[4], 0.5, 1e-12);
    CHECK_NEAR(l.dlogits[5], 0.0, 1e-12);
}

TEST(loss_smoothing_value_and_gradient) {
    std::vector<double> z{0.3, -1.2, 2.0, 0.7, 0.1, 0.0, -0.4, 1.5};
    const std::vector<std::size_t> labels{2, 0};
    LossResult l = smoothed_cross_entropy({0.0, 0.0, 0.0, 0.0}, 1, 4, {1}, 0.2);
    CHECK_NEAR(l.loss, std::log(4.0), 1e-12);
    CHECK_NEAR(l.dlogits[1], 0.25 - 0.85, 1e-12);
    CHECK_NEAR(l.dlogits[0], 0.25 - 0.05, 1e-12);
    for (double eps : {0.0, 0.1, 0.6}) {
        const LossResult got = smoothed_cross_entropy(z, 2, 4, labels, eps);
        double direct = 0.0;
        for (std::size_t r = 0; r < 2; ++r) {
            double sum = 0.0;
            for (std::size_t c = 0; c < 4; ++c) sum += std::exp(z[r * 4 + c]);
            for (std::size_t c = 0; c < 4; ++c) {
                const double t = eps / 4.0 + (c == labels[r] ? 1.0 - eps : 0.0);
                direct -= t * (z[r * 4 + c] - std::log(sum)) / 2.0;
            }
        }
        CHECK_NEAR(got.loss, direct, 1e-12);
        for (std::size_t i = 0; i < 8; ++i) {
            const double fd = numeric(&z[i], [&] { return smoothed_cross_entropy(z, 2, 4, labels, eps).loss; });
            CHECK_NEAR(got.dlogits[i], fd, 1e-8);
        }
    }
}

static void check_net(Conv2d layer, std::size_t window, std::size_t pstride, double eps, std::size_t n, std::size_t h,
                      std::size_t w, const std::vector<std::size_t>& labels) {
    TinyNet net(layer, window, pstride, eps);
    Tensor4 x(n, layer.w.c, h, w);
    fill(x.v, 0.3);
    Tensor4 dx;
    const double value = net.loss_and_gradients(x, labels, &dx);
    CHECK_NEAR(value, net.loss(x, labels), 1e-12);
    auto loss = [&] { return net.loss(x, labels); };
    for (std::size_t i = 0; i < x.v.size(); ++i) CHECK_NEAR(dx.v[i], numeric(&x.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < net.conv.w.v.size(); ++i) CHECK_NEAR(net.conv.dw.v[i], numeric(&net.conv.w.v[i], loss), 1e-7);
    for (std::size_t o = 0; o < net.conv.b.size(); ++o) CHECK_NEAR(net.conv.db[o], numeric(&net.conv.b[o], loss), 1e-7);
}

TEST(net_gradients_overlapping_pool_and_smoothing) {
    check_net(seeded(1, 2, 3, 1, 1), 3, 1, 0.1, 2, 4, 4, {3, 6});
}

TEST(net_gradients_strided_rectangular_batch) {
    check_net(seeded(2, 2, 3, 2, 1), 2, 1, 0.2, 3, 7, 9, {0, 11, 5});
    check_net(seeded(1, 3, 2, 1, 0), 2, 2, 0.0, 2, 5, 7, {4, 17});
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

TEST(rejects_bad_arguments) {
    int n = 0;
    n += throws<std::invalid_argument>([] { Conv2d l(1, 1, 0, 1, 0); });
    n += throws<std::invalid_argument>([] { Conv2d l(1, 1, 2, 0, 0); });
    Conv2d layer(2, 1, 3, 1, 0);
    n += throws<std::invalid_argument>([&] { layer.forward(Tensor4(1, 1, 4, 4)); });
    n += throws<std::invalid_argument>([&] { layer.forward(Tensor4(1, 2, 2, 5)); });
    n += throws<std::invalid_argument>([&] { layer.backward(Tensor4(1, 2, 4, 4), Tensor4(1, 1, 3, 2)); });
    n += throws<std::invalid_argument>([] { max_pool(Tensor4(1, 1, 3, 3), 0, 1); });
    n += throws<std::invalid_argument>([] { max_pool(Tensor4(1, 1, 3, 3), 2, 0); });
    n += throws<std::invalid_argument>([] { max_pool(Tensor4(1, 1, 3, 2), 3, 1); });
    n += throws<std::invalid_argument>([] {
        Tensor4 x(1, 1, 4, 4);
        max_pool_backward(x, max_pool(x, 2, 2), Tensor4(1, 1, 3, 3));
    });
    n += throws<std::invalid_argument>([] { smoothed_cross_entropy({0.0, 0.0}, 1, 2, {0}, 1.0); });
    n += throws<std::invalid_argument>([] { smoothed_cross_entropy({0.0, 0.0}, 1, 2, {0}, -0.1); });
    n += throws<std::invalid_argument>([] { smoothed_cross_entropy({0.0, 0.0, 0.0}, 1, 2, {0}, 0.0); });
    n += throws<std::invalid_argument>([] { smoothed_cross_entropy({0.0, 0.0}, 1, 2, {0, 1}, 0.0); });
    CHECK_EQ(n, 13);
    CHECK_EQ(throws<std::out_of_range>([] { smoothed_cross_entropy({0.0, 0.0}, 1, 2, {2}, 0.0); }), 1);
}

TEST_MAIN
