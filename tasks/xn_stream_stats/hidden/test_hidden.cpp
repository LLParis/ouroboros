#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "compensated.hpp"
#include "covariance.hpp"
#include "mini_test.hpp"
#include "running_stats.hpp"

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

struct Lcg {
    std::uint64_t s;
    explicit Lcg(std::uint64_t seed) : s(seed * 2654435761ULL + 12345) {}
    double uniform() {  // in [-1, 1)
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        return double((s >> 11) & ((1ULL << 53) - 1)) / double(1ULL << 52) - 1.0;
    }
};

struct Ref {
    long double w = 0, mean = 0, m2 = 0, m3 = 0;
};

// Careful two-pass reference in extended precision.
static Ref reference(const std::vector<double>& x, const std::vector<double>& w) {
    Ref r;
    long double sx = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        r.w += w[i];
        sx += static_cast<long double>(w[i]) * x[i];
    }
    r.mean = sx / r.w;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const long double d = x[i] - r.mean;
        r.m2 += w[i] * d * d;
        r.m3 += w[i] * d * d * d;
    }
    return r;
}

static double ref_skew(const Ref& r) { return static_cast<double>((r.m3 / r.w) / std::pow(r.m2 / r.w, 1.5L)); }

static void expect_rel(double got, double want, double rel) { CHECK_NEAR(got, want, rel * std::fabs(want)); }

TEST(compensated_merge_keeps_both_corrections) {
    CompensatedSum a, b;
    a.add(1e100);
    a.add(1.0);
    b.add(-1e100);
    b.add(1.0);
    a.merge(b);
    CHECK_EQ(a.value(), 2.0);
    CHECK_EQ(b.value(), -1e100);
    CompensatedSum t;
    for (int i = 0; i < 10; ++i) t.add(0.1);
    CHECK_EQ(t.value(), 1.0);
    CompensatedSum e, f;
    e.merge(f);
    CHECK_EQ(e.value(), 0.0);
    f.add(3.0);
    e.merge(f);
    CHECK_EQ(e.value(), 3.0);
    int n = 0;
    n += throws<std::invalid_argument>([&] { e.add(std::numeric_limits<double>::infinity()); });
    n += throws<std::invalid_argument>([&] { e.add(std::numeric_limits<double>::quiet_NaN()); });
    CHECK_EQ(n, 2);
    CHECK_EQ(e.value(), 3.0);
}

TEST(weighted_sum_is_compensated_across_merges) {
    RunningStats s;
    for (double x : {1.0, 1e100, 1.0, -1e100}) s.add(x);
    CHECK_EQ(s.sum(), 2.0);
    RunningStats a, b;
    a.add(1e100);
    a.add(1.0);
    b.add(-1e100);
    b.add(1.0);
    a.merge(b);
    CHECK_EQ(a.sum(), 2.0);
    RunningStats w;
    w.add(0.5, 4.0);
    w.add(1e100, 0.5);
    w.add(-5e99, 1.0);
    w.add(0.25, 2.0);
    CHECK_EQ(w.sum(), 2.5);
}

TEST(merge_reproduces_skewness) {
    Lcg g(3);
    std::vector<double> x;
    for (int i = 0; i < 600; ++i) {
        const double u = g.uniform();
        x.push_back(u * u * u * 5.0 + 2.0);
    }
    RunningStats all;
    for (double v : x) all.add(v);
    const std::size_t cuts[] = {0, 7, 8, 150, 420, 600};
    RunningStats merged;
    for (int c = 0; c < 5; ++c) {
        RunningStats part;
        for (std::size_t i = cuts[c]; i < cuts[c + 1]; ++i) part.add(x[i]);
        merged.merge(part);
    }
    const Ref r = reference(x, std::vector<double>(x.size(), 1.0));
    CHECK_NEAR(all.skewness(), ref_skew(r), 1e-10);
    CHECK_NEAR(merged.skewness(), ref_skew(r), 1e-10);
    expect_rel(merged.variance(), static_cast<double>(r.m2 / (r.w - 1)), 1e-10);
    CHECK_EQ(merged.count(), std::size_t(600));
    // Merging in the other direction (large into small) agrees too.
    RunningStats small, large;
    for (std::size_t i = 0; i < 3; ++i) small.add(x[i]);
    for (std::size_t i = 3; i < 600; ++i) large.add(x[i]);
    small.merge(large);
    CHECK_NEAR(small.skewness(), ref_skew(r), 1e-10);
}

TEST(merging_empty_accumulators) {
    RunningStats e1, e2;
    e1.merge(e2);
    CHECK_EQ(e1.count(), std::size_t(0));
    CHECK(std::isnan(e1.mean()));
    for (double x : {4.0, 6.0, 11.0}) e1.add(x);
    CHECK_NEAR(e1.mean(), 7.0, 1e-14);
    CHECK_NEAR(e1.variance(), 13.0, 1e-13);
    CHECK_EQ(e1.min(), 4.0);
    RunningStats full;
    for (double x : {-3.0, 1.0, 8.0}) full.add(x);
    RunningStats copy = full;
    copy.merge(RunningStats());
    CHECK_EQ(copy.mean(), full.mean());
    CHECK_EQ(copy.variance(), full.variance());
    CHECK_EQ(copy.min(), -3.0);
    CHECK_EQ(copy.max(), 8.0);
    RunningStats empty;
    empty.merge(full);
    CHECK_NEAR(empty.mean(), full.mean(), 1e-15);
    CHECK_NEAR(empty.variance(), full.variance(), 1e-14);
    CHECK_NEAR(empty.skewness(), full.skewness(), 1e-14);
    CHECK_EQ(empty.min(), -3.0);
    CHECK_EQ(empty.max(), 8.0);
    CHECK_EQ(empty.count(), std::size_t(3));
}

TEST(empty_and_single_sample) {
    RunningStats e;
    CHECK_EQ(e.count(), std::size_t(0));
    CHECK_EQ(e.weight(), 0.0);
    CHECK_EQ(e.sum(), 0.0);
    CHECK(std::isnan(e.mean()));
    CHECK(std::isnan(e.variance(Variance::Population)));
    CHECK(std::isnan(e.variance(Variance::Sample)));
    CHECK(std::isnan(e.skewness()));
    CHECK(std::isnan(e.min()));
    CHECK(std::isnan(e.max()));
    RunningStats one;
    one.add(-2.5);
    CHECK_EQ(one.mean(), -2.5);
    CHECK_EQ(one.variance(Variance::Population), 0.0);
    CHECK(std::isnan(one.variance(Variance::Sample)));
    CHECK(std::isnan(one.skewness()));
    CHECK_EQ(one.min(), -2.5);
    CHECK_EQ(one.max(), -2.5);
    RunningStats same;
    for (int i = 0; i < 5; ++i) same.add(0.1);
    CHECK_EQ(same.variance(Variance::Population), 0.0);
    CHECK(std::isnan(same.skewness()));
}

TEST(fractional_weights) {
    RunningStats a;
    a.add(1.0, 0.5);
    a.add(3.0, 0.25);
    CHECK_NEAR(a.weight(), 0.75, 0.0);
    CHECK_EQ(a.count(), std::size_t(2));
    CHECK(std::isnan(a.variance(Variance::Sample)));
    CHECK_NEAR(a.mean(), 1.25 / 0.75, 1e-15);
    const std::vector<double> x{1.0, 3.0, 4.0, -2.0};
    const std::vector<double> w{0.5, 1.25, 0.75, 0.5};
    RunningStats b;
    for (std::size_t i = 0; i < x.size(); ++i) b.add(x[i], w[i]);
    const Ref r = reference(x, w);
    CHECK_NEAR(b.mean(), static_cast<double>(r.mean), 1e-14);
    expect_rel(b.variance(Variance::Population), static_cast<double>(r.m2 / r.w), 1e-13);
    expect_rel(b.variance(Variance::Sample), static_cast<double>(r.m2 / (r.w - 1)), 1e-13);
    CHECK_NEAR(b.skewness(), ref_skew(r), 1e-13);
    RunningStats c;
    c.add(5.0, 1.0);
    CHECK(std::isnan(c.variance(Variance::Sample)));
}

TEST(integer_weights_match_repetition_for_all_moments) {
    RunningStats w, r;
    const double xs[] = {2.0, -1.0, 7.5, 0.25, 3.0};
    const int ks[] = {3, 1, 2, 5, 4};
    for (int i = 0; i < 5; ++i) {
        w.add(xs[i], double(ks[i]));
        for (int k = 0; k < ks[i]; ++k) r.add(xs[i]);
    }
    CHECK_EQ(w.count(), std::size_t(5));
    CHECK_NEAR(w.mean(), r.mean(), 1e-14);
    CHECK_NEAR(w.variance(), r.variance(), 1e-13);
    CHECK_NEAR(w.variance(Variance::Population), r.variance(Variance::Population), 1e-13);
    CHECK_NEAR(w.skewness(), r.skewness(), 1e-13);
    CHECK_NEAR(w.sum(), r.sum(), 1e-13);
}

TEST(zero_weight_is_ignored) {
    RunningStats a, b;
    a.add(100.0, 0.0);
    for (double x : {1.0, 2.0, 6.0}) {
        a.add(x);
        b.add(x);
    }
    a.add(-50.0, 0.0);
    CHECK_EQ(a.count(), std::size_t(3));
    CHECK_EQ(a.weight(), 3.0);
    CHECK_EQ(a.mean(), b.mean());
    CHECK_EQ(a.variance(), b.variance());
    CHECK_EQ(a.min(), 1.0);
    CHECK_EQ(a.max(), 6.0);
    CHECK_EQ(a.sum(), 9.0);
    CovarianceStats c;
    c.add(5.0, 5.0, 0.0);
    CHECK_EQ(c.count(), std::size_t(0));
    CHECK(std::isnan(c.mean_x()));
    c.add(1.0, 2.0);
    c.add(3.0, 4.0);
    CHECK_NEAR(c.covariance(), 2.0, 1e-15);
}

TEST(invalid_input_leaves_state_unchanged) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    RunningStats s;
    s.add(2.0);
    s.add(4.0);
    int n = 0;
    n += throws<std::invalid_argument>([&] { s.add(nan); });
    n += throws<std::invalid_argument>([&] { s.add(-inf); });
    n += throws<std::invalid_argument>([&] { s.add(1.0, -1.0); });
    n += throws<std::invalid_argument>([&] { s.add(1.0, inf); });
    n += throws<std::invalid_argument>([&] { s.add(1.0, nan); });
    CovarianceStats c;
    c.add(1.0, 1.0);
    c.add(2.0, 3.0);
    n += throws<std::invalid_argument>([&] { c.add(1.0, 1.0, -0.5); });
    n += throws<std::invalid_argument>([&] { c.add(1.0, 1.0, inf); });
    n += throws<std::invalid_argument>([&] { c.add(nan, 1.0); });
    CHECK_EQ(n, 8);
    CHECK_EQ(s.count(), std::size_t(2));
    CHECK_EQ(s.weight(), 2.0);
    CHECK_EQ(s.mean(), 3.0);
    CHECK_EQ(s.variance(), 2.0);
    CHECK_EQ(s.min(), 2.0);
    CHECK_EQ(s.max(), 4.0);
    CHECK_EQ(c.count(), std::size_t(2));
    CHECK_NEAR(c.covariance(), 1.0, 1e-15);
}

TEST(large_offset_with_weights_and_chunks) {
    Lcg g(9);
    std::vector<double> x, w;
    for (int i = 0; i < 3000; ++i) {
        const double u = g.uniform();
        x.push_back(1e9 + u * u * u + 0.3 * u);
        w.push_back(0.5 + double(i % 4) * 0.75);
    }
    RunningStats merged;
    for (std::size_t start = 0; start < x.size(); start += 337) {
        RunningStats part;
        for (std::size_t i = start; i < std::min(x.size(), start + 337); ++i) part.add(x[i], w[i]);
        merged.merge(part);
    }
    const Ref r = reference(x, w);
    CHECK_NEAR(merged.mean(), static_cast<double>(r.mean), 1e-6);
    expect_rel(merged.variance(Variance::Population), static_cast<double>(r.m2 / r.w), 1e-6);
    expect_rel(merged.variance(Variance::Sample), static_cast<double>(r.m2 / (r.w - 1)), 1e-6);
    CHECK_NEAR(merged.skewness(), ref_skew(r), 1e-4);
}

TEST(covariance_chunks_weights_and_offset) {
    Lcg g(17);
    std::vector<double> x, y, w;
    for (int i = 0; i < 2000; ++i) {
        const double u = g.uniform(), v = g.uniform();
        x.push_back(1e8 + u);
        y.push_back(-3e8 + 0.5 * u + 0.25 * v);
        w.push_back(1.0 + double(i % 3));
    }
    long double W = 0, mx = 0, my = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        W += w[i];
        mx += static_cast<long double>(w[i]) * x[i];
        my += static_cast<long double>(w[i]) * y[i];
    }
    mx /= W;
    my /= W;
    long double cxy = 0, cxx = 0, cyy = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        cxy += w[i] * (x[i] - mx) * (y[i] - my);
        cxx += w[i] * (x[i] - mx) * (x[i] - mx);
        cyy += w[i] * (y[i] - my) * (y[i] - my);
    }
    CovarianceStats merged;
    for (std::size_t start = 0; start < x.size(); start += 413) {
        CovarianceStats part;
        for (std::size_t i = start; i < std::min(x.size(), start + 413); ++i) part.add(x[i], y[i], w[i]);
        merged.merge(part);
    }
    CHECK_EQ(merged.count(), std::size_t(2000));
    CHECK_NEAR(merged.mean_x(), static_cast<double>(mx), 1e-6);
    CHECK_NEAR(merged.mean_y(), static_cast<double>(my), 1e-6);
    expect_rel(merged.covariance(Variance::Population), static_cast<double>(cxy / W), 1e-6);
    expect_rel(merged.covariance(Variance::Sample), static_cast<double>(cxy / (W - 1)), 1e-6);
    CHECK_NEAR(merged.correlation(), static_cast<double>(cxy / std::sqrt(cxx * cyy)), 1e-6);
}

TEST(correlation_bounds_and_degenerate_cases) {
    CovarianceStats line;
    for (int i = 0; i < 50; ++i) {
        const double x = 1e9 + 0.37 * double(i);
        line.add(x, -3.0 * x + 7.0);
    }
    const double r = line.correlation();
    CHECK(r >= -1.0 && r <= 1.0);
    CHECK_NEAR(r, -1.0, 1e-12);
    CovarianceStats up;
    for (int i = 0; i < 30; ++i) up.add(0.1 * double(i), 0.3 * double(i) + 0.7);
    CHECK(up.correlation() <= 1.0);
    CHECK_NEAR(up.correlation(), 1.0, 1e-12);
    CovarianceStats flat;
    for (int i = 0; i < 10; ++i) flat.add(0.1, double(i));
    CHECK(std::isnan(flat.correlation()));
    CHECK_EQ(flat.covariance(), 0.0);
    CovarianceStats empty;
    CHECK(std::isnan(empty.correlation()));
    CHECK(std::isnan(empty.covariance(Variance::Population)));
    CHECK(std::isnan(empty.mean_y()));
    CovarianceStats one;
    one.add(2.0, 3.0, 0.5);
    CHECK_EQ(one.covariance(Variance::Population), 0.0);
    CHECK(std::isnan(one.covariance(Variance::Sample)));
    one.add(4.0, 1.0, 0.25);
    CHECK(std::isnan(one.covariance(Variance::Sample)));
    CovarianceStats e1, e2;
    e1.merge(e2);
    e1.add(1.0, 1.0);
    e1.add(3.0, 5.0);
    CHECK_NEAR(e1.covariance(), 4.0, 1e-15);
}

TEST(long_stream_against_two_pass) {
    Lcg g(29);
    std::vector<double> x;
    for (int i = 0; i < 100000; ++i) {
        const double u = g.uniform();
        x.push_back(1e6 + 10.0 * u * std::fabs(u) + u);
    }
    RunningStats merged;
    std::size_t start = 0, len = 1;
    while (start < x.size()) {
        RunningStats part;
        for (std::size_t i = start; i < std::min(x.size(), start + len); ++i) part.add(x[i]);
        merged.merge(part);
        start += len;
        len = len * 3 + 1;
    }
    const Ref r = reference(x, std::vector<double>(x.size(), 1.0));
    CHECK_EQ(merged.count(), std::size_t(100000));
    CHECK_NEAR(merged.mean(), static_cast<double>(r.mean), 1e-8);
    expect_rel(merged.variance(), static_cast<double>(r.m2 / (r.w - 1)), 1e-9);
    CHECK_NEAR(merged.skewness(), ref_skew(r), 1e-6);
    long double total = 0;
    for (double v : x) total += v;
    expect_rel(merged.sum(), static_cast<double>(total), 1e-15);
}

TEST_MAIN

