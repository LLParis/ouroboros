#include <limits>
#include <stdexcept>

#include "mini_test.hpp"
#include "rowsoft.hpp"

static const OpenFlags all_open;

// Straightforward extended-precision evaluation of the definitions in the header.
static std::vector<double> reference(const LogitBatch& b, double t, const OpenFlags& open, bool logs) {
    std::vector<double> out(b.z.size());
    for (std::size_t r = 0; r < b.rows; ++r) {
        long double top = -std::numeric_limits<long double>::infinity();
        for (std::size_t c = 0; c < b.cols; ++c) {
            const std::size_t i = r * b.cols + c;
            if (open.empty() || open[i]) top = std::fmax(top, static_cast<long double>(b.z[i]) / t);
        }
        long double sum = 0.0L;
        for (std::size_t c = 0; c < b.cols; ++c) {
            const std::size_t i = r * b.cols + c;
            if (open.empty() || open[i]) sum += std::exp(static_cast<long double>(b.z[i]) / t - top);
        }
        for (std::size_t c = 0; c < b.cols; ++c) {
            const std::size_t i = r * b.cols + c;
            if (!open.empty() && !open[i]) {
                out[i] = logs ? -std::numeric_limits<double>::infinity() : 0.0;
                continue;
            }
            const long double lp = static_cast<long double>(b.z[i]) / t - top - std::log(sum);
            out[i] = static_cast<double>(logs ? lp : std::exp(lp));
        }
    }
    return out;
}

TEST(softmax_huge_logits_rows_sum_to_one) {
    LogitBatch b{3, 4, {1e6, 1e6 - 1.0, 1e6 + 1.0, -1e6,
                        -5e5, -5e5 + 0.25, -5e5 - 0.5, -5e5,
                        800.0, 0.0, -800.0, 799.0}};
    std::vector<double> p = row_softmax(b, 0.5, all_open);
    std::vector<double> want = reference(b, 0.5, all_open, false);
    for (std::size_t r = 0; r < 3; ++r) {
        double sum = 0.0;
        for (std::size_t c = 0; c < 4; ++c) {
            CHECK(std::isfinite(p[r * 4 + c]));
            CHECK_NEAR(p[r * 4 + c], want[r * 4 + c], 1e-12);
            sum += p[r * 4 + c];
        }
        CHECK_NEAR(sum, 1.0, 1e-12);
    }
    CHECK_NEAR(p[2], 1.0 / (1.0 + std::exp(-4.0) + std::exp(-2.0)), 1e-12);
}

TEST(softmax_closed_entries_leave_the_sum) {
    LogitBatch b{2, 3, {1.0, 2.0, 3.0, 0.0, 0.0, 0.0}};
    std::vector<double> p = row_softmax(b, 1.0, {1, 0, 1, 1, 1, 1});
    CHECK_NEAR(p[0], 1.0 / (1.0 + std::exp(2.0)), 1e-12);
    CHECK_EQ(p[1], 0.0);
    CHECK_NEAR(p[2], std::exp(2.0) / (1.0 + std::exp(2.0)), 1e-12);
    CHECK_NEAR(p[3] + p[4] + p[5], 1.0, 1e-12);
    std::vector<double> q = row_softmax({1, 3, {5.0, 4000.0, 5.0}}, 1.0, {1, 0, 1});
    CHECK_NEAR(q[0], 0.5, 1e-12);
    CHECK_EQ(q[1], 0.0);
}

TEST(log_softmax_applies_temperature_inside) {
    std::vector<double> one = row_log_softmax({1, 2, {0.0, 2.0}}, 2.0, all_open);
    CHECK_NEAR(one[0], -std::log1p(std::exp(1.0)), 1e-12);
    CHECK_NEAR(one[1], 1.0 - std::log1p(std::exp(1.0)), 1e-12);
    LogitBatch b{2, 3, {1.0, 2.0, 4.0, -3.0, 0.0, 3.0}};
    for (double t : {0.25, 2.0, 7.5}) {
        std::vector<double> lp = row_log_softmax(b, t, all_open);
        std::vector<double> want = reference(b, t, all_open, true);
        for (std::size_t i = 0; i < 6; ++i) CHECK_NEAR(lp[i], want[i], 1e-11);
    }
}

TEST(log_softmax_far_tail_is_exact) {
    std::vector<double> lp = row_log_softmax({2, 2, {0.0, -5000.0, 3.0, 3.0}}, 0.5, all_open);
    CHECK_NEAR(lp[0], 0.0, 1e-12);
    CHECK_NEAR(lp[1], -10000.0, 1e-9);
    CHECK_NEAR(lp[2], -std::log(2.0), 1e-12);
    std::vector<double> closed = row_log_softmax({1, 3, {1e5, -1e5, 1e5}}, 1.0, {1, 1, 0});
    CHECK_NEAR(closed[1], -2e5, 1e-9);
    CHECK(std::isinf(closed[2]) && closed[2] < 0.0);
}

TEST(cross_entropy_rectangular_batch) {
    LogitBatch b{4, 3, {0.5, -1.0, 2.0, 1.5, 1.5, 0.0, -2.0, 0.25, 0.75, 3.0, 1.0, -1.0}};
    std::vector<std::size_t> labels{2, 0, 1, 1};
    std::vector<double> want = reference(b, 1.0, all_open, true);
    double expect = 0.0;
    for (std::size_t r = 0; r < 4; ++r) expect -= want[r * 3 + labels[r]];
    CHECK_NEAR(mean_cross_entropy(b, labels, 1.0, all_open), expect / 4.0, 1e-12);
    LogitBatch wide{1, 5, {0.0, 0.0, 0.0, 0.0, 0.0}};
    CHECK_NEAR(mean_cross_entropy(wide, {3}, 1.0, all_open), std::log(5.0), 1e-12);
}

TEST(cross_entropy_tiny_probability) {
    LogitBatch b{2, 2, {0.0, -800.0, -900.0, 0.0}};
    CHECK_NEAR(mean_cross_entropy(b, {1, 0}, 1.0, all_open), 850.0, 1e-9);
    CHECK_NEAR(mean_cross_entropy(b, {0, 1}, 1.0, all_open), 0.0, 1e-12);
}

TEST(cross_entropy_with_temperature_and_flags) {
    LogitBatch b{2, 3, {0.2, 0.9, -0.4, 1.1, -0.3, 0.6}};
    OpenFlags open{1, 0, 1, 1, 1, 0};
    std::vector<double> want = reference(b, 0.25, open, true);
    const double expect = -(want[2] + want[3]) / 2.0;
    CHECK_NEAR(mean_cross_entropy(b, {2, 0}, 0.25, open), expect, 1e-11);
    const double first = std::log1p(std::exp((0.2 + 0.4) / 0.25));
    const double second = std::log1p(std::exp((-0.3 - 1.1) / 0.25));
    CHECK_NEAR(expect, (first + second) / 2.0, 1e-11);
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
    const LogitBatch good{2, 2, {0.0, 1.0, 2.0, 3.0}};
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    int n = 0;
    n += throws<std::invalid_argument>([&] { row_softmax({0, 2, {}}, 1.0, all_open); });
    n += throws<std::invalid_argument>([&] { row_log_softmax({2, 2, {1.0, 2.0, 3.0}}, 1.0, all_open); });
    n += throws<std::invalid_argument>([&] { row_softmax(good, 1.0, {1, 1, 1}); });
    n += throws<std::invalid_argument>([&] { row_softmax(good, 0.0, all_open); });
    n += throws<std::invalid_argument>([&] { row_log_softmax(good, -1.0, all_open); });
    n += throws<std::invalid_argument>([&] { row_softmax(good, inf, all_open); });
    n += throws<std::invalid_argument>([&] { mean_cross_entropy(good, {0, 1}, nan, all_open); });
    n += throws<std::invalid_argument>([&] { mean_cross_entropy(good, {0}, 1.0, all_open); });
    CHECK_EQ(n, 8);
    n = 0;
    n += throws<std::out_of_range>([&] { mean_cross_entropy(good, {0, 2}, 1.0, all_open); });
    n += throws<std::domain_error>([&] { row_softmax(good, 1.0, {1, 1, 0, 0}); });
    n += throws<std::domain_error>([&] { row_log_softmax(good, 1.0, {0, 0, 1, 1}); });
    n += throws<std::domain_error>([&] { mean_cross_entropy(good, {0, 1}, 1.0, {1, 1, 1, 0}); });
    CHECK_EQ(n, 4);
}

TEST_MAIN
