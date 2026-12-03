#include "conv2d.hpp"
#include "mini_test.hpp"

// Values 1, 2, 3, ... in row-major order.
static Plane ramp(std::size_t h, std::size_t w) {
    Plane p(h, w);
    for (std::size_t i = 0; i < p.v.size(); ++i) p.v[i] = double(i + 1);
    return p;
}

TEST(out_size_plain_cases) {
    CHECK_EQ(conv_out_size(5, 3, 1, 0, 1), std::size_t(3));
    CHECK_EQ(conv_out_size(7, 3, 2, 0, 1), std::size_t(3));
    CHECK_EQ(conv_out_size(5, 3, 1, 1, 1), std::size_t(5));
    CHECK_EQ(conv_out_size(8, 2, 2, 0, 1), std::size_t(4));
}

TEST(out_size_with_dilation) {
    CHECK_EQ(conv_out_size(7, 3, 1, 0, 2), std::size_t(3));
    CHECK_EQ(conv_out_size(9, 2, 1, 0, 3), std::size_t(6));
}

TEST(valid_3x3_on_4x4) {
    Plane k(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0});
    Plane out = conv2d(ramp(4, 4), k, {});
    CHECK_EQ(out.h, std::size_t(2));
    CHECK_EQ(out.w, std::size_t(2));
    CHECK_NEAR(out.at(0, 0), 348.0, 1e-12);
    CHECK_NEAR(out.at(0, 1), 393.0, 1e-12);
    CHECK_NEAR(out.at(1, 0), 528.0, 1e-12);
    CHECK_NEAR(out.at(1, 1), 573.0, 1e-12);
}

TEST(stride_two_picks_every_other_cell) {
    Plane k(1, 1, {2.0});
    ConvSpec s;
    s.stride_h = 2;
    s.stride_w = 2;
    Plane out = conv2d(ramp(5, 5), k, s);
    CHECK_EQ(out.h, std::size_t(3));
    CHECK_EQ(out.w, std::size_t(3));
    CHECK_NEAR(out.at(0, 0), 2.0, 1e-12);
    CHECK_NEAR(out.at(1, 2), 30.0, 1e-12);
    CHECK_NEAR(out.at(2, 0), 42.0, 1e-12);
}

TEST(same_padding_with_centre_tap) {
    Plane in = ramp(3, 3);
    Plane k(3, 3);
    k.at(1, 1) = 1.0;
    ConvSpec s;
    s.pad_h = 1;
    s.pad_w = 1;
    Plane out = conv2d(in, k, s);
    CHECK_EQ(out.h, std::size_t(3));
    CHECK_EQ(out.w, std::size_t(3));
    for (std::size_t i = 0; i < 9; ++i) CHECK_NEAR(out.v[i], in.v[i], 1e-12);
}

TEST(dilated_kernel_reaches_corners) {
    Plane k(2, 2, {1.0, 1.0, 1.0, 1.0});
    ConvSpec s;
    s.dil_h = 2;
    s.dil_w = 2;
    Plane out = conv2d(ramp(5, 5), k, s);
    CHECK_EQ(out.h, std::size_t(3));
    CHECK_EQ(out.w, std::size_t(3));
    CHECK_NEAR(out.at(0, 0), 28.0, 1e-12);
    CHECK_NEAR(out.at(2, 2), 76.0, 1e-12);
}

TEST_MAIN
