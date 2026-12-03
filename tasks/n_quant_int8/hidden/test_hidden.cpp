#include <limits>
#include <stdexcept>

#include "mini_test.hpp"
#include "quant8.hpp"

static void expect_codes(const std::vector<std::int8_t>& got, const std::vector<int>& want) {
    CHECK_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK_EQ(int(got[i]), want[i]);
}

TEST(round_half_even_table) {
    CHECK_EQ(round_half_even(-0.5), 0.0);
    CHECK_EQ(round_half_even(-1.5), -2.0);
    CHECK_EQ(round_half_even(-2.5), -2.0);
    CHECK_EQ(round_half_even(-3.5), -4.0);
    CHECK_EQ(round_half_even(4.5), 4.0);
    CHECK_EQ(round_half_even(5.5), 6.0);
    CHECK_EQ(round_half_even(126.5), 126.0);
    CHECK_EQ(round_half_even(-127.5), -128.0);
    CHECK_EQ(round_half_even(1e15 + 0.5), 1e15);
    CHECK_EQ(round_half_even(1e15 + 1.5), 1e15 + 2.0);
    CHECK_EQ(round_half_even(0.49999999999999994), 0.0);
    CHECK_EQ(round_half_even(-0.49999999999999994), 0.0);
    CHECK_EQ(round_half_even(2.5000000000000004), 3.0);
    CHECK_EQ(round_half_even(1e300), 1e300);
    CHECK_EQ(round_half_even(-7.0), -7.0);
}

TEST(quantize_ties_follow_the_even_rule) {
    const std::vector<double> x{0.25, 0.75, 1.25, -0.25, -0.75, -1.25};
    expect_codes(quantize(x, {0.5, 0}), {0, 2, 2, 0, -2, -2});
    expect_codes(quantize(x, {0.5, 1}), {1, 3, 3, 1, -1, -1});
}

TEST(zero_point_is_added_before_the_clamp) {
    expect_codes(quantize({50.0, 20.0, -300.0, 27.0, 28.0}, {1.0, 100}), {127, 120, -128, 127, 127});
    expect_codes(quantize({-50.0, -28.0, -27.0, 300.0, 227.0, 226.0}, {1.0, -100}), {-128, -128, -127, 127, 127, 126});
    expect_codes(quantize({255.0, 254.0, 0.0, -1.0}, {1.0, -128}), {127, 126, -128, -128});
    expect_codes(quantize({-255.0, -254.0, 0.0, 1.0}, {1.0, 127}), {-128, -127, 127, 127});
}

TEST(infinities_saturate_and_nan_is_rejected) {
    const double inf = std::numeric_limits<double>::infinity();
    expect_codes(quantize({inf, -inf, 1e300, -1e300}, {0.5, 5}), {127, -128, 127, -128});
    expect_codes(quantize({inf, -inf}, {1e-3, -128}), {127, -128});
    int threw = 0;
    try {
        quantize({0.0, std::numeric_limits<double>::quiet_NaN()}, {1.0, 0});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 1);
}

TEST(params_widen_the_interval_to_zero) {
    QuantParams a = choose_params(1.0, 3.0);
    CHECK_NEAR(a.scale, 3.0 / 255.0, 1e-15);
    CHECK_EQ(a.zero_point, -128);
    QuantParams b = choose_params(-3.0, -1.0);
    CHECK_NEAR(b.scale, 3.0 / 255.0, 1e-15);
    CHECK_EQ(b.zero_point, 127);
    QuantParams c = choose_params(5.0, 5.0);
    CHECK_NEAR(c.scale, 5.0 / 255.0, 1e-15);
    CHECK_EQ(c.zero_point, -128);
    QuantParams d = choose_params(-2.0, -2.0);
    CHECK_NEAR(d.scale, 2.0 / 255.0, 1e-15);
    CHECK_EQ(d.zero_point, 127);
    QuantParams e = choose_params(0.0, 0.0);
    CHECK_EQ(e.scale, 1.0);
    CHECK_EQ(e.zero_point, 0);
    for (const QuantParams& qp : {a, b, c, d, e, choose_params(-0.3, 2.1)}) {
        std::vector<double> zero = dequantize(quantize({0.0}, qp), qp);
        CHECK_EQ(zero[0], 0.0);
    }
}

TEST(params_zero_point_ties) {
    CHECK_EQ(choose_params(-1.0, 1.0).zero_point, 0);
    CHECK_EQ(choose_params(-2.5, 2.5).zero_point, 0);
    CHECK_EQ(choose_params(-31.0, 71.0).zero_point, -50);
    CHECK_NEAR(choose_params(-31.0, 71.0).scale, 0.4, 1e-15);
    CHECK_EQ(choose_params(-3.0, 5.0).zero_point, -32);
    CHECK_EQ(choose_params(-5.0, 12.0).zero_point, -53);
}

TEST(dequantize_covers_the_full_code_range) {
    std::vector<double> low = dequantize({127, -128, 0}, {0.5, -128});
    CHECK_NEAR(low[0], 127.5, 1e-12);
    CHECK_NEAR(low[1], 0.0, 1e-12);
    CHECK_NEAR(low[2], 64.0, 1e-12);
    std::vector<double> high = dequantize({-128, 127, 0}, {0.5, 127});
    CHECK_NEAR(high[0], -127.5, 1e-12);
    CHECK_NEAR(high[1], 0.0, 1e-12);
    CHECK_NEAR(high[2], -63.5, 1e-12);
}

TEST(round_trip_error_is_at_most_half_a_step) {
    const double bounds[][2] = {{-0.3, 2.1}, {0.5, 9.0}, {-6.0, -1.0}, {-1.0, 1.0}};
    for (const auto& b : bounds) {
        const QuantParams qp = choose_params(b[0], b[1]);
        const double lo = b[0] < 0.0 ? b[0] : 0.0, hi = b[1] > 0.0 ? b[1] : 0.0;
        std::vector<double> x;
        for (int j = 0; j <= 400; ++j) x.push_back(lo + (hi - lo) * double(j) / 400.0);
        const std::vector<std::int8_t> codes = quantize(x, qp);
        const std::vector<double> back = dequantize(codes, qp);
        for (std::size_t j = 0; j < x.size(); ++j) {
            CHECK(std::fabs(back[j] - x[j]) <= 0.5 * qp.scale * (1.0 + 1e-9) + 1e-12);
            if (j > 0) CHECK(int(codes[j]) >= int(codes[j - 1]));
        }
        CHECK_EQ(int(codes.front()), -128);
        CHECK(int(codes.back()) >= 126);
    }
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
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    int n = 0;
    for (const QuantParams& bad : {QuantParams{0.0, 0}, QuantParams{-0.5, 0}, QuantParams{nan, 0}, QuantParams{inf, 0},
                                   QuantParams{1.0, 128}, QuantParams{1.0, -129}}) {
        n += rejects([&] { quantize({1.0}, bad); });
        n += rejects([&] { dequantize({1}, bad); });
    }
    CHECK_EQ(n, 12);
    n = 0;
    n += rejects([&] { choose_params(2.0, 1.0); });
    n += rejects([&] { choose_params(nan, 1.0); });
    n += rejects([&] { choose_params(0.0, inf); });
    n += rejects([&] { choose_params(-inf, 0.0); });
    CHECK_EQ(n, 4);
}

TEST_MAIN
