#include "attention.hpp"
#include "mini_test.hpp"

static Mat filled(std::size_t r, std::size_t c, double scale) {
    Mat m(r, c);
    for (std::size_t i = 0; i < m.v.size(); ++i) m.v[i] = scale * std::sin(double(i) * 1.7 + scale);
    return m;
}

TEST(softmax_small_row) {
    std::vector<double> p = softmax({1.0, 2.0, 3.0});
    double t = std::exp(1.0) + std::exp(2.0) + std::exp(3.0);
    CHECK_NEAR(p[0], std::exp(1.0) / t, 1e-12);
    CHECK_NEAR(p[2], std::exp(3.0) / t, 1e-12);
}

TEST(softmax_wide_spread) {
    std::vector<double> p = softmax({1000.0, 0.0, -1000.0});
    CHECK_NEAR(p[0], 1.0, 1e-12);
    CHECK_NEAR(p[1], 0.0, 1e-12);
    CHECK_NEAR(p[2], 0.0, 1e-12);
}

TEST(cross_entropy_of_unlikely_target) {
    CHECK_NEAR(cross_entropy({0.0, -800.0}, 1), 800.0, 1e-9);
    CHECK_NEAR(cross_entropy({0.0, -800.0}, 0), 0.0, 1e-12);
    CHECK_NEAR(cross_entropy({2.0, 2.0}, 1), std::log(2.0), 1e-12);
}

TEST(cross_attention_more_keys_than_queries) {
    Mat q(2, 2), k = filled(3, 2, 1.0), v(3, 2);
    for (std::size_t j = 0; j < 3; ++j) {
        v(j, 0) = double(j + 1);
        v(j, 1) = 10.0 * double(j + 1);
    }
    Mat out = attention(q, k, v, nullptr);
    CHECK_NEAR(out(0, 0), 2.0, 1e-12);
    CHECK_NEAR(out(1, 1), 20.0, 1e-12);
}

TEST(masked_rows) {
    Mat q = filled(2, 3, 0.5), k = filled(2, 3, 0.8), v = filled(2, 2, 2.0), mask(2, 2);
    mask(1, 0) = 1.0;
    Mat out = attention(q, k, v, &mask);
    CHECK_EQ(out(0, 0), 0.0);
    CHECK_EQ(out(0, 1), 0.0);
    CHECK_NEAR(out(1, 0), v(0, 0), 1e-12);
    CHECK_NEAR(out(1, 1), v(0, 1), 1e-12);
}

TEST(two_heads_of_three_features) {
    Mat q = filled(2, 6, 0.9), k = filled(2, 6, 1.3), v = filled(2, 4, 1.1);
    Mat out = multi_head(q, k, v, 2, nullptr);
    for (std::size_t h = 0; h < 2; ++h) {
        Mat qh(2, 3), kh(2, 3), vh(2, 2);
        for (std::size_t r = 0; r < 2; ++r) {
            for (std::size_t c = 0; c < 3; ++c) {
                qh(r, c) = q(r, 3 * h + c);
                kh(r, c) = k(r, 3 * h + c);
            }
            for (std::size_t c = 0; c < 2; ++c) vh(r, c) = v(r, 2 * h + c);
        }
        Mat expect = attention(qh, kh, vh, nullptr);
        for (std::size_t r = 0; r < 2; ++r)
            for (std::size_t c = 0; c < 2; ++c) CHECK_NEAR(out(r, 2 * h + c), expect(r, c), 1e-12);
    }
}

TEST_MAIN
