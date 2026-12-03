#include <stdexcept>

#include "conv2d.hpp"
#include "mini_test.hpp"

static Plane ramp(std::size_t h, std::size_t w) {
    Plane p(h, w);
    for (std::size_t i = 0; i < p.v.size(); ++i) p.v[i] = double(i + 1);
    return p;
}

static Plane wavy(std::size_t h, std::size_t w, double phase) {
    Plane p(h, w);
    for (std::size_t i = 0; i < p.v.size(); ++i) p.v[i] = std::sin(0.9 * double(i) + phase) + 0.01 * double(i);
    return p;
}

// Reference: copy the input into an explicitly zero-padded array, then slide
// the kernel over it with no bounds logic at all.
static Plane reference(const Plane& in, const Plane& k, const ConvSpec& s) {
    const std::size_t ph = in.h + 2 * s.pad_h, pw = in.w + 2 * s.pad_w;
    std::vector<double> padded(ph * pw, 0.0);
    for (std::size_t y = 0; y < in.h; ++y) {
        for (std::size_t x = 0; x < in.w; ++x) padded[(y + s.pad_h) * pw + x + s.pad_w] = in.at(y, x);
    }
    const std::size_t span_h = s.dil_h * (k.h - 1) + 1, span_w = s.dil_w * (k.w - 1) + 1;
    if (span_h > ph || span_w > pw) return Plane(0, 0);
    Plane out((ph - span_h) / s.stride_h + 1, (pw - span_w) / s.stride_w + 1);
    for (std::size_t i = 0; i < out.h; ++i) {
        for (std::size_t j = 0; j < out.w; ++j) {
            for (std::size_t a = 0; a < k.h; ++a) {
                for (std::size_t b = 0; b < k.w; ++b) {
                    out.at(i, j) += padded[(i * s.stride_h + a * s.dil_h) * pw + j * s.stride_w + b * s.dil_w] * k.at(a, b);
                }
            }
        }
    }
    return out;
}

static void expect_same(const Plane& got, const Plane& want) {
    CHECK_EQ(got.h, want.h);
    CHECK_EQ(got.w, want.w);
    CHECK_EQ(got.v.size(), want.v.size());
    for (std::size_t i = 0; i < want.v.size(); ++i) CHECK_NEAR(got.v[i], want.v[i], 1e-10);
}

static ConvSpec make(std::size_t sh, std::size_t sw, std::size_t ph, std::size_t pw, std::size_t dh, std::size_t dw) {
    ConvSpec s;
    s.stride_h = sh;
    s.stride_w = sw;
    s.pad_h = ph;
    s.pad_w = pw;
    s.dil_h = dh;
    s.dil_w = dw;
    return s;
}

TEST(out_size_table) {
    CHECK_EQ(conv_out_size(10, 3, 1, 0, 1), std::size_t(8));
    CHECK_EQ(conv_out_size(10, 3, 2, 1, 1), std::size_t(5));
    CHECK_EQ(conv_out_size(11, 4, 3, 2, 1), std::size_t(4));
    CHECK_EQ(conv_out_size(16, 3, 2, 2, 3), std::size_t(7));
    CHECK_EQ(conv_out_size(5, 5, 1, 0, 1), std::size_t(1));
    CHECK_EQ(conv_out_size(5, 1, 4, 0, 1), std::size_t(2));
    CHECK_EQ(conv_out_size(6, 2, 5, 0, 1), std::size_t(1));
    CHECK_EQ(conv_out_size(224, 7, 2, 3, 1), std::size_t(112));
    CHECK_EQ(conv_out_size(32, 3, 1, 1, 1), std::size_t(32));
    CHECK_EQ(conv_out_size(9, 3, 1, 4, 4), std::size_t(9));
    CHECK_EQ(conv_out_size(5, 1, 1, 0, 7), std::size_t(5));
}

TEST(kernel_that_does_not_fit_gives_empty_output) {
    CHECK_EQ(conv_out_size(2, 5, 1, 0, 1), std::size_t(0));
    CHECK_EQ(conv_out_size(4, 3, 1, 0, 2), std::size_t(0));
    CHECK_EQ(conv_out_size(3, 3, 2, 0, 2), std::size_t(0));
    CHECK_EQ(conv_out_size(2, 5, 1, 1, 1), std::size_t(0));
    CHECK_EQ(conv_out_size(2, 5, 1, 2, 1), std::size_t(2));
    Plane k(3, 3, {1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0});
    for (const Plane& in : {ramp(2, 6), ramp(6, 2)}) {
        Plane out = conv2d(in, k, {});
        CHECK_EQ(out.h, std::size_t(0));
        CHECK_EQ(out.w, std::size_t(0));
        CHECK(out.v.empty());
    }
}

TEST(same_padding_on_rectangles) {
    expect_same(conv2d(wavy(5, 7, 0.3), wavy(3, 3, 1.1), make(1, 1, 1, 1, 1, 1)),
                reference(wavy(5, 7, 0.3), wavy(3, 3, 1.1), make(1, 1, 1, 1, 1, 1)));
    Plane out = conv2d(wavy(4, 9, 0.7), wavy(5, 3, 2.0), make(1, 1, 2, 1, 1, 1));
    CHECK_EQ(out.h, std::size_t(4));
    CHECK_EQ(out.w, std::size_t(9));
    expect_same(out, reference(wavy(4, 9, 0.7), wavy(5, 3, 2.0), make(1, 1, 2, 1, 1, 1)));
}

TEST(strides_differ_per_axis) {
    Plane one(1, 1, {1.0});
    Plane picked = conv2d(ramp(4, 6), one, make(1, 3, 0, 0, 1, 1));
    CHECK_EQ(picked.h, std::size_t(4));
    CHECK_EQ(picked.w, std::size_t(2));
    CHECK_NEAR(picked.at(2, 1), 16.0, 1e-12);
    CHECK_NEAR(picked.at(3, 0), 19.0, 1e-12);
    for (const ConvSpec& s : {make(2, 3, 0, 0, 1, 1), make(3, 1, 1, 2, 1, 1), make(1, 4, 2, 0, 1, 1)}) {
        expect_same(conv2d(wavy(9, 11, 0.1), wavy(3, 2, 0.5), s), reference(wavy(9, 11, 0.1), wavy(3, 2, 0.5), s));
    }
}

TEST(dilation_differs_per_axis) {
    for (const ConvSpec& s : {make(1, 1, 2, 3, 3, 4), make(1, 1, 0, 0, 2, 1), make(1, 1, 1, 1, 1, 5)}) {
        expect_same(conv2d(wavy(10, 12, 0.4), wavy(3, 2, 0.8), s), reference(wavy(10, 12, 0.4), wavy(3, 2, 0.8), s));
    }
    Plane out = conv2d(ramp(7, 7), Plane(3, 3, {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0}), make(1, 1, 0, 0, 2, 3));
    CHECK_EQ(out.h, std::size_t(3));
    CHECK_EQ(out.w, std::size_t(1));
    CHECK_NEAR(out.at(0, 0), 1.0 + 35.0, 1e-12);
    CHECK_NEAR(out.at(2, 0), 15.0 + 49.0, 1e-12);
}

TEST(sweep_of_small_shapes) {
    int compared = 0;
    for (std::size_t h : {1u, 3u, 6u}) {
        for (std::size_t w : {2u, 5u}) {
            for (std::size_t kh : {1u, 2u, 3u}) {
                for (std::size_t kw : {1u, 3u}) {
                    for (unsigned code = 0; code < 144; ++code) {
                        const ConvSpec s = make(1 + code % 2, 1 + code / 2 % 2, code / 4 % 3, code / 12 % 3,
                                                1 + code / 36 % 2, 1 + code / 72 % 2);
                        const Plane in = wavy(h, w, 0.2 * double(code)), k = wavy(kh, kw, 1.5);
                        const Plane want = reference(in, k, s);
                        if (want.h == 0) continue;
                        expect_same(conv2d(in, k, s), want);
                        ++compared;
                    }
                }
            }
        }
    }
    CHECK(compared > 2000);
}

TEST(padding_wider_than_the_kernel) {
    Plane k(2, 2, {1.0, 1.0, 1.0, 1.0});
    Plane out = conv2d(ramp(2, 2), k, make(1, 1, 3, 3, 1, 1));
    CHECK_EQ(out.h, std::size_t(7));
    CHECK_EQ(out.w, std::size_t(7));
    CHECK_NEAR(out.at(0, 0), 0.0, 1e-12);
    CHECK_NEAR(out.at(1, 1), 0.0, 1e-12);
    CHECK_NEAR(out.at(2, 2), 1.0, 1e-12);
    CHECK_NEAR(out.at(3, 3), 10.0, 1e-12);
    CHECK_NEAR(out.at(4, 4), 4.0, 1e-12);
    CHECK_NEAR(out.at(6, 6), 0.0, 1e-12);
    double total = 0.0;
    for (double v : out.v) total += v;
    CHECK_NEAR(total, 40.0, 1e-12);
}

TEST(kernel_is_not_flipped) {
    Plane in(3, 3);
    in.at(1, 1) = 1.0;
    Plane k(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0});
    Plane out = conv2d(in, k, make(1, 1, 1, 1, 1, 1));
    CHECK_EQ(out.h, std::size_t(3));
    CHECK_NEAR(out.at(0, 0), 9.0, 1e-12);
    CHECK_NEAR(out.at(0, 2), 7.0, 1e-12);
    CHECK_NEAR(out.at(1, 1), 5.0, 1e-12);
    CHECK_NEAR(out.at(2, 0), 3.0, 1e-12);
    CHECK_NEAR(out.at(2, 2), 1.0, 1e-12);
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

TEST(rejects_bad_arguments) {
    const Plane in = ramp(4, 4), k = ramp(2, 2);
    int n = 0;
    n += rejects([&] { conv_out_size(5, 0, 1, 0, 1); });
    n += rejects([&] { conv_out_size(5, 3, 0, 0, 1); });
    n += rejects([&] { conv_out_size(5, 3, 1, 0, 0); });
    n += rejects([&] { conv2d(in, k, make(0, 1, 0, 0, 1, 1)); });
    n += rejects([&] { conv2d(in, k, make(1, 0, 0, 0, 1, 1)); });
    n += rejects([&] { conv2d(in, k, make(1, 1, 0, 0, 0, 1)); });
    n += rejects([&] { conv2d(in, k, make(1, 1, 0, 0, 1, 0)); });
    n += rejects([&] { conv2d(in, Plane(0, 3), {}); });
    n += rejects([&] { conv2d(in, Plane(2, 0), {}); });
    n += rejects([&] { conv2d(Plane(2, 2, {1.0, 2.0, 3.0}), k, {}); });
    n += rejects([&] { conv2d(in, Plane(2, 2, {1.0, 2.0, 3.0, 4.0, 5.0}), {}); });
    CHECK_EQ(n, 11);
}

TEST_MAIN
