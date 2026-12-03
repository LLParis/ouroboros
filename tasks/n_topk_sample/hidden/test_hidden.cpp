#include <limits>
#include <stdexcept>

#include "mini_test.hpp"
#include "nucleus.hpp"

static void expect_close(const std::vector<double>& got, const std::vector<double>& want) {
    CHECK_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        CHECK_NEAR(got[i], want[i], 1e-12);
        if (want[i] == 0.0) CHECK_EQ(got[i], 0.0);
    }
}

// Integer weights 1..11 with many repeats.
static std::vector<double> lumpy(std::size_t n) {
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i) w[i] = double((i * 37) % 11 + 1);
    return w;
}

// Rank order by repeated selection: largest weight first, lowest index first
// among equal weights.
static std::vector<std::size_t> rank_order(const std::vector<double>& w) {
    std::vector<char> used(w.size(), 0);
    std::vector<std::size_t> order;
    for (std::size_t r = 0; r < w.size(); ++r) {
        std::size_t best = w.size();
        for (std::size_t i = 0; i < w.size(); ++i) {
            if (!used[i] && (best == w.size() || w[i] > w[best])) best = i;
        }
        used[best] = 1;
        order.push_back(best);
    }
    return order;
}

static std::vector<double> keep_first(const std::vector<double>& w, const std::vector<std::size_t>& order,
                                      std::size_t count) {
    std::vector<double> out(w.size(), 0.0);
    double sum = 0.0;
    for (std::size_t j = 0; j < count; ++j) sum += w[order[j]];
    for (std::size_t j = 0; j < count; ++j) out[order[j]] = w[order[j]] / sum;
    return out;
}

TEST(top_k_ties_keep_the_lower_index) {
    expect_close(top_k_filter({0.2, 0.3, 0.2, 0.3}, 3), {0.25, 0.375, 0.0, 0.375});
    expect_close(top_k_filter({0.2, 0.3, 0.2, 0.3}, 1), {0.0, 1.0, 0.0, 0.0});
    expect_close(top_k_filter({0.25, 0.25, 0.25, 0.25}, 2), {0.5, 0.5, 0.0, 0.0});
    expect_close(top_k_filter({0.1, 0.3, 0.3, 0.3}, 2), {0.0, 0.5, 0.5, 0.0});
}

TEST(top_k_matches_ranked_selection) {
    const std::vector<double> w = lumpy(50);
    const std::vector<std::size_t> order = rank_order(w);
    for (std::size_t k : {1u, 5u, 17u, 33u, 50u, 80u}) {
        const std::vector<double> out = top_k_filter(w, k);
        const std::size_t count = k < 50 ? k : 50;
        expect_close(out, keep_first(w, order, count));
        std::size_t nonzero = 0;
        double sum = 0.0;
        for (double x : out) {
            nonzero += x != 0.0;
            sum += x;
        }
        CHECK_EQ(nonzero, count);
        CHECK_NEAR(sum, 1.0, 1e-12);
    }
}

TEST(top_k_scales_unnormalized_weights) {
    expect_close(top_k_filter({4.0, 2.0, 2.0, 8.0}, 2), {1.0 / 3.0, 0.0, 0.0, 2.0 / 3.0});
    expect_close(top_k_filter({4.0, 2.0, 2.0, 8.0}, 4), {0.25, 0.125, 0.125, 0.5});
    expect_close(top_k_filter({4.0, 2.0, 2.0, 8.0}, 9), {0.25, 0.125, 0.125, 0.5});
    expect_close(top_k_filter({0.0, 0.0, 3.0}, 2), {0.0, 0.0, 1.0});
}

TEST(top_p_exact_boundaries) {
    expect_close(top_p_filter({0.5, 0.25, 0.125, 0.125}, 0.5), {1.0, 0.0, 0.0, 0.0});
    expect_close(top_p_filter({0.5, 0.25, 0.125, 0.125}, 0.500001), {2.0 / 3.0, 1.0 / 3.0, 0.0, 0.0});
    expect_close(top_p_filter({0.5, 0.25, 0.125, 0.125}, 0.76), {4.0 / 7.0, 2.0 / 7.0, 1.0 / 7.0, 0.0});
    expect_close(top_p_filter({0.125, 0.5, 0.25, 0.125}, 0.3), {0.0, 1.0, 0.0, 0.0});
}

TEST(top_p_ties_keep_the_lower_index) {
    expect_close(top_p_filter({0.25, 0.25, 0.25, 0.25}, 0.5), {0.5, 0.5, 0.0, 0.0});
    expect_close(top_p_filter({0.25, 0.25, 0.25, 0.25}, 0.6), {1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0, 0.0});
    expect_close(top_p_filter({0.125, 0.375, 0.125, 0.375}, 0.8), {1.0 / 7.0, 3.0 / 7.0, 0.0, 3.0 / 7.0});
    expect_close(top_p_filter({0.5, 0.25, 0.25}, 0.75), {2.0 / 3.0, 1.0 / 3.0, 0.0});
}

TEST(top_p_always_keeps_one_entry) {
    expect_close(top_p_filter({0.9, 0.1}, 0.05), {1.0, 0.0});
    expect_close(top_p_filter({0.2, 0.5, 0.3}, 1e-9), {0.0, 1.0, 0.0});
    expect_close(top_p_filter({1.0}, 0.5), {1.0});
}

TEST(top_p_scales_unnormalized_weights) {
    expect_close(top_p_filter({5.0, 3.0, 2.0}, 0.7), {0.625, 0.375, 0.0});
    expect_close(top_p_filter({50.0, 30.0, 20.0}, 0.4), {1.0, 0.0, 0.0});
    expect_close(top_p_filter({8.0, 4.0, 2.0, 2.0}, 0.75), {2.0 / 3.0, 1.0 / 3.0, 0.0, 0.0});
    expect_close(top_p_filter({0.05, 0.03, 0.02}, 0.9), {0.5, 0.3, 0.2});
    const std::vector<double> w = lumpy(40);
    const std::vector<std::size_t> order = rank_order(w);
    double total = 0.0;
    for (double x : w) total += x;
    for (double p : {0.1234, 0.4321, 0.8765}) {
        std::size_t count = 0;
        double run = 0.0;
        while (count < w.size()) {
            run += w[order[count++]];
            if (run / total >= p) break;
        }
        expect_close(top_p_filter(w, p), keep_first(w, order, count));
    }
}

TEST(sample_index_boundaries_and_zero_weights) {
    const std::vector<double> w{0.0, 0.25, 0.0, 0.5, 0.25, 0.0};
    const std::vector<double> big{0.0, 2.0, 0.0, 4.0, 2.0, 0.0};
    for (const std::vector<double>& v : {w, big}) {
        CHECK_EQ(sample_index(v, 0.0), std::size_t(1));
        CHECK_EQ(sample_index(v, 0.2), std::size_t(1));
        CHECK_EQ(sample_index(v, 0.25), std::size_t(3));
        CHECK_EQ(sample_index(v, 0.74), std::size_t(3));
        CHECK_EQ(sample_index(v, 0.75), std::size_t(4));
        CHECK_EQ(sample_index(v, std::nextafter(1.0, 0.0)), std::size_t(4));
    }
    CHECK_EQ(sample_index({3.0}, 0.999), std::size_t(0));
    CHECK_EQ(sample_index({1.0, 1.0, 1.0, 1.0}, 0.5), std::size_t(2));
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
    const std::vector<double> ok{0.5, 0.5};
    int n = 0;
    for (const std::vector<double>& bad :
         {std::vector<double>{}, std::vector<double>{0.5, -0.1}, std::vector<double>{0.5, nan},
          std::vector<double>{inf, 1.0}, std::vector<double>{0.0, 0.0}}) {
        n += rejects([&] { top_k_filter(bad, 1); });
        n += rejects([&] { top_p_filter(bad, 0.5); });
        n += rejects([&] { sample_index(bad, 0.5); });
    }
    CHECK_EQ(n, 15);
    n = 0;
    n += rejects([&] { top_k_filter(ok, 0); });
    n += rejects([&] { top_p_filter(ok, 0.0); });
    n += rejects([&] { top_p_filter(ok, -0.1); });
    n += rejects([&] { top_p_filter(ok, 1.5); });
    n += rejects([&] { top_p_filter(ok, nan); });
    n += rejects([&] { sample_index(ok, 1.0); });
    n += rejects([&] { sample_index(ok, -0.1); });
    n += rejects([&] { sample_index(ok, nan); });
    CHECK_EQ(n, 8);
}

TEST_MAIN
