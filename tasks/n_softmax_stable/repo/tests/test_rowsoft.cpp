#include "mini_test.hpp"
#include "rowsoft.hpp"

static const OpenFlags all_open;

TEST(softmax_two_small_rows) {
    LogitBatch b{2, 3, {1.0, 2.0, 3.0, 0.0, 0.0, 0.0}};
    std::vector<double> p = row_softmax(b, 1.0, all_open);
    const double t = std::exp(1.0) + std::exp(2.0) + std::exp(3.0);
    CHECK_NEAR(p[0], std::exp(1.0) / t, 1e-12);
    CHECK_NEAR(p[2], std::exp(3.0) / t, 1e-12);
    CHECK_NEAR(p[4], 1.0 / 3.0, 1e-12);
}

TEST(softmax_temperature_flattens) {
    LogitBatch b{1, 2, {0.0, 4.0}};
    std::vector<double> p = row_softmax(b, 4.0, all_open);
    CHECK_NEAR(p[0], 1.0 / (1.0 + std::exp(1.0)), 1e-12);
    CHECK_NEAR(p[1], std::exp(1.0) / (1.0 + std::exp(1.0)), 1e-12);
}

TEST(softmax_large_logits_stay_finite) {
    LogitBatch b{1, 3, {1000.0, 1001.0, 999.0}};
    std::vector<double> p = row_softmax(b, 1.0, all_open);
    const double t = 1.0 + std::exp(1.0) + std::exp(-1.0);
    CHECK_NEAR(p[0], 1.0 / t, 1e-12);
    CHECK_NEAR(p[1], std::exp(1.0) / t, 1e-12);
    CHECK_NEAR(p[2], std::exp(-1.0) / t, 1e-12);
}

TEST(log_softmax_square_batch) {
    LogitBatch b{2, 2, {0.0, 1.0, 2.0, -1.0}};
    std::vector<double> lp = row_log_softmax(b, 1.0, all_open);
    CHECK_NEAR(lp[0], -std::log1p(std::exp(1.0)), 1e-12);
    CHECK_NEAR(lp[1], 1.0 - std::log1p(std::exp(1.0)), 1e-12);
    CHECK_NEAR(lp[2], -std::log1p(std::exp(-3.0)), 1e-12);
    CHECK_NEAR(lp[3], -3.0 - std::log1p(std::exp(-3.0)), 1e-12);
}

TEST(log_softmax_closed_entry) {
    LogitBatch b{1, 3, {0.5, 9.0, 0.5}};
    std::vector<double> lp = row_log_softmax(b, 1.0, {1, 0, 1});
    CHECK_NEAR(lp[0], -std::log(2.0), 1e-12);
    CHECK(std::isinf(lp[1]) && lp[1] < 0.0);
    CHECK_NEAR(lp[2], -std::log(2.0), 1e-12);
}

TEST(cross_entropy_is_mean_over_rows) {
    LogitBatch b{3, 2, {0.0, 1.0, 2.0, 0.0, 1.0, 1.0}};
    const double expect = (std::log1p(std::exp(-1.0)) + std::log1p(std::exp(-2.0)) + std::log(2.0)) / 3.0;
    CHECK_NEAR(mean_cross_entropy(b, {1, 0, 0}, 1.0, all_open), expect, 1e-12);
}

TEST_MAIN
