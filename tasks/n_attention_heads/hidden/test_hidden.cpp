#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "attention.hpp"
#include "mini_test.hpp"

static Mat random_mat(std::size_t r, std::size_t c, double scale, unsigned seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-scale, scale);
    Mat m(r, c);
    for (double& x : m.v) x = value(gen);
    return m;
}

static Mat reference(const Mat& q, const Mat& k, const Mat& v, const Mat* mask, std::size_t c0, std::size_t dw,
                     std::size_t e0, std::size_t ew) {
    Mat out(q.rows, ew);
    for (std::size_t i = 0; i < q.rows; ++i) {
        std::vector<long double> s(k.rows, 0.0L);
        long double top = -1e300L;
        bool any = false;
        for (std::size_t j = 0; j < k.rows; ++j) {
            if (mask && (*mask)(i, j) == 0.0) continue;
            for (std::size_t c = 0; c < dw; ++c) s[j] += (long double)q(i, c0 + c) * k(j, c0 + c);
            s[j] /= std::sqrt((long double)dw);
            top = std::max(top, s[j]);
            any = true;
        }
        if (!any) continue;
        long double total = 0.0L;
        std::vector<long double> w(k.rows, 0.0L);
        for (std::size_t j = 0; j < k.rows; ++j) {
            if (mask && (*mask)(i, j) == 0.0) continue;
            w[j] = std::exp(s[j] - top);
            total += w[j];
        }
        for (std::size_t j = 0; j < k.rows; ++j)
            for (std::size_t c = 0; c < ew; ++c) out(i, c) += double(w[j] / total * v(j, e0 + c));
    }
    return out;
}

TEST(softmax_random_huge_logits) {
    std::mt19937 gen(1);
    std::uniform_real_distribution<double> value(-1e4, 1e4);
    for (int trial = 0; trial < 50; ++trial) {
        std::vector<double> x(17);
        for (double& e : x) e = value(gen);
        std::vector<double> p = softmax(x);
        double top = *std::max_element(x.begin(), x.end()), total = 0.0, ref = 0.0;
        for (double e : x) ref += std::exp(e - top);
        for (std::size_t i = 0; i < x.size(); ++i) {
            CHECK(std::isfinite(p[i]));
            CHECK_NEAR(p[i], std::exp(x[i] - top) / ref, 1e-12);
            total += p[i];
        }
        CHECK_NEAR(total, 1.0, 1e-12);
    }
}

TEST(softmax_with_negative_infinity) {
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<double> p = softmax({-inf, 3.0, -inf, 3.0});
    CHECK_EQ(p[0], 0.0);
    CHECK_NEAR(p[1], 0.5, 1e-12);
    CHECK_NEAR(p[3], 0.5, 1e-12);
}

TEST(cross_entropy_matches_log_sum_exp) {
    std::mt19937 gen(2);
    std::uniform_real_distribution<double> value(-3000.0, 3000.0);
    for (int trial = 0; trial < 50; ++trial) {
        std::vector<double> x(9);
        for (double& e : x) e = value(gen);
        double top = *std::max_element(x.begin(), x.end()), sum = 0.0;
        for (double e : x) sum += std::exp(e - top);
        std::size_t t = std::size_t(trial) % x.size();
        double expect = top + std::log(sum) - x[t];
        CHECK(std::isfinite(cross_entropy(x, t)));
        CHECK_NEAR(cross_entropy(x, t), expect, 1e-9 * (1.0 + expect));
    }
}

TEST(attention_matches_reference_both_shapes) {
    for (auto [m, n] : {std::pair<std::size_t, std::size_t>{5, 2}, {2, 7}, {4, 4}, {1, 9}, {9, 1}}) {
        Mat q = random_mat(m, 3, 2.0, unsigned(m * 10 + n)), k = random_mat(n, 3, 2.0, unsigned(n * 10 + m));
        Mat v = random_mat(n, 4, 1.0, unsigned(m + n));
        Mat out = attention(q, k, v, nullptr), ref = reference(q, k, v, nullptr, 0, 3, 0, 4);
        CHECK_EQ(out.rows, m);
        for (std::size_t i = 0; i < out.v.size(); ++i) CHECK_NEAR(out.v[i], ref.v[i], 1e-12);
    }
}

TEST(attention_random_masks) {
    Mat q = random_mat(6, 4, 3.0, 3), k = random_mat(5, 4, 3.0, 4), v = random_mat(5, 3, 1.0, 5);
    Mat mask(6, 5);
    std::mt19937 gen(6);
    for (double& x : mask.v) x = double(gen() % 2);
    for (std::size_t j = 0; j < 5; ++j) mask(2, j) = 0.0;
    Mat out = attention(q, k, v, &mask), ref = reference(q, k, v, &mask, 0, 4, 0, 3);
    for (std::size_t i = 0; i < out.v.size(); ++i) CHECK_NEAR(out.v[i], ref.v[i], 1e-12);
    for (std::size_t c = 0; c < 3; ++c) CHECK_EQ(out(2, c), 0.0);
}

TEST(multi_head_matches_reference) {
    for (auto [d, e, heads] : {std::tuple<std::size_t, std::size_t, std::size_t>{6, 4, 2}, {12, 9, 3}, {8, 8, 4}, {5, 10, 5}, {6, 6, 1}}) {
        Mat q = random_mat(3, d, 1.5, unsigned(d)), k = random_mat(4, d, 1.5, unsigned(d + 50));
        Mat v = random_mat(4, e, 1.0, unsigned(e + 90));
        Mat out = multi_head(q, k, v, heads, nullptr);
        const std::size_t dw = d / heads, ew = e / heads;
        for (std::size_t h = 0; h < heads; ++h) {
            Mat ref = reference(q, k, v, nullptr, h * dw, dw, h * ew, ew);
            for (std::size_t r = 0; r < 3; ++r)
                for (std::size_t c = 0; c < ew; ++c) CHECK_NEAR(out(r, h * ew + c), ref(r, c), 1e-12);
        }
    }
}

TEST(key_order_does_not_matter) {
    Mat q = random_mat(3, 4, 2.0, 7), k = random_mat(5, 4, 2.0, 8), v = random_mat(5, 2, 1.0, 9);
    Mat k2(5, 4), v2(5, 2);
    const std::size_t order[5] = {3, 0, 4, 1, 2};
    for (std::size_t j = 0; j < 5; ++j) {
        for (std::size_t c = 0; c < 4; ++c) k2(j, c) = k(order[j], c);
        for (std::size_t c = 0; c < 2; ++c) v2(j, c) = v(order[j], c);
    }
    Mat a = multi_head(q, k, v, 2, nullptr), b = multi_head(q, k2, v2, 2, nullptr);
    for (std::size_t i = 0; i < a.v.size(); ++i) CHECK_NEAR(a.v[i], b.v[i], 1e-12);
}

TEST(rejects_bad_shapes) {
    Mat q(2, 6), k(3, 6), v(3, 4), bad_k(3, 5), mask(3, 3);
    int threw = 0;
    for (std::size_t heads : {0u, 4u, 3u}) {
        try {
            multi_head(q, k, v, heads, nullptr);
        } catch (const std::invalid_argument&) {
            ++threw;
        }
    }
    try {
        attention(q, bad_k, v, nullptr);
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    try {
        attention(q, k, v, &mask);
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 5);
}

TEST_MAIN
