#include "mini_test.hpp"
#include "quant8.hpp"

TEST(round_ties_go_to_even) {
    CHECK_EQ(round_half_even(0.5), 0.0);
    CHECK_EQ(round_half_even(1.5), 2.0);
    CHECK_EQ(round_half_even(2.5), 2.0);
    CHECK_EQ(round_half_even(3.5), 4.0);
}

TEST(round_ordinary_values) {
    CHECK_EQ(round_half_even(0.4), 0.0);
    CHECK_EQ(round_half_even(0.6), 1.0);
    CHECK_EQ(round_half_even(-1.2), -1.0);
    CHECK_EQ(round_half_even(-2.7), -3.0);
    CHECK_EQ(round_half_even(7.0), 7.0);
}

TEST(choose_params_covers_the_interval) {
    QuantParams a = choose_params(-1.0, 3.0);
    CHECK_NEAR(a.scale, 4.0 / 255.0, 1e-15);
    CHECK_EQ(a.zero_point, -64);
    QuantParams b = choose_params(0.0, 2.55);
    CHECK_NEAR(b.scale, 0.01, 1e-15);
    CHECK_EQ(b.zero_point, -128);
}

TEST(quantize_plain_values) {
    std::vector<std::int8_t> q = quantize({0.0, 0.34, -1.26, 5.0}, {0.1, 0});
    CHECK_EQ(int(q[0]), 0);
    CHECK_EQ(int(q[1]), 3);
    CHECK_EQ(int(q[2]), -13);
    CHECK_EQ(int(q[3]), 50);
    std::vector<std::int8_t> shifted = quantize({1.0, -2.0}, {0.5, 3});
    CHECK_EQ(int(shifted[0]), 5);
    CHECK_EQ(int(shifted[1]), -1);
}

TEST(quantize_saturates_at_both_ends) {
    std::vector<std::int8_t> q = quantize({1000.0, -1000.0, 127.4, -128.4}, {1.0, 0});
    CHECK_EQ(int(q[0]), 127);
    CHECK_EQ(int(q[1]), -128);
    CHECK_EQ(int(q[2]), 127);
    CHECK_EQ(int(q[3]), -128);
}

TEST(dequantize_small_codes) {
    std::vector<double> x = dequantize({3, 13, -7}, {0.25, 3});
    CHECK_NEAR(x[0], 0.0, 1e-15);
    CHECK_NEAR(x[1], 2.5, 1e-15);
    CHECK_NEAR(x[2], -2.5, 1e-15);
}

TEST_MAIN
