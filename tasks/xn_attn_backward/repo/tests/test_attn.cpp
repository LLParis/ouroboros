#include <cmath>
#include <stdexcept>

#include "attention.hpp"
#include "block.hpp"
#include "mini_test.hpp"
#include "softmax.hpp"

static const double kE = std::exp(1.0);

TEST(softmax_of_a_plain_row) {
    Mat P = masked_softmax(Mat::of(2, 3, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0}), {1, 1, 1, 1, 1, 1});
    for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(P.at(0, j), 1.0 / 3.0, 1e-12);
    const double total = kE + kE * kE + kE * kE * kE;
    CHECK_NEAR(P.at(1, 0), kE / total, 1e-12);
    CHECK_NEAR(P.at(1, 1), kE * kE / total, 1e-12);
    CHECK_NEAR(P.at(1, 2), kE * kE * kE / total, 1e-12);
}

TEST(softmax_skips_masked_positions) {
    Mat P = masked_softmax(Mat::of(2, 3, {1.0, 5.0, 0.0, 2.0, 2.0, 2.0}), {1, 0, 1, 0, 0, 0});
    CHECK_NEAR(P.at(0, 0), kE / (kE + 1.0), 1e-12);
    CHECK_EQ(P.at(0, 1), 0.0);
    CHECK_NEAR(P.at(0, 2), 1.0 / (kE + 1.0), 1e-12);
    for (std::size_t j = 0; j < 3; ++j) CHECK_EQ(P.at(1, j), 0.0);
}

// Two tokens that are the unit vectors, one key column, identity values.
static AttnParams unit_params() {
    AttnParams p;
    p.Wq = Mat::of(2, 1, {1.0, 2.0});
    p.Wk = Mat::of(2, 1, {1.0, 0.0});
    p.Wv = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    p.Wo = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    return p;
}

TEST(attention_weights_with_one_key_column) {
    const Mat X = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    AttnOut out = attention_forward(X, unit_params(), 2, false);
    // S = [[1, 0], [2, 0]] because the key width is 1.
    CHECK_NEAR(out.A.at(0, 0), kE / (kE + 1.0), 1e-12);
    CHECK_NEAR(out.A.at(0, 1), 1.0 / (kE + 1.0), 1e-12);
    CHECK_NEAR(out.A.at(1, 0), kE * kE / (kE * kE + 1.0), 1e-12);
    CHECK_NEAR(out.A.at(1, 1), 1.0 / (kE * kE + 1.0), 1e-12);
    for (std::size_t e = 0; e < 4; ++e) CHECK_NEAR(out.Y.a[e], out.A.a[e], 1e-12);
}

TEST(causal_first_token_sees_itself) {
    const Mat X = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    AttnOut out = attention_forward(X, unit_params(), 2, true);
    CHECK_NEAR(out.A.at(0, 0), 1.0, 1e-12);
    CHECK_EQ(out.A.at(0, 1), 0.0);
    CHECK_NEAR(out.A.at(1, 0), kE * kE / (kE * kE + 1.0), 1e-12);
    CHECK_NEAR(out.A.at(1, 1), 1.0 / (kE * kE + 1.0), 1e-12);
}

// Zero queries make the attention uniform, so every output row is the mean
// value row times Wo.
static AttnParams mean_params() {
    AttnParams p;
    p.Wq = Mat::of(2, 1, {0.0, 0.0});
    p.Wk = Mat::of(2, 1, {1.0, -1.0});
    p.Wv = Mat::of(2, 3, {1.0, 0.0, 1.0, 0.0, 1.0, 1.0});
    p.Wo = Mat::of(3, 2, {1.0, 0.0, 0.0, 1.0, 1.0, 1.0});
    return p;
}

TEST(output_is_projected_mean_of_values) {
    const Mat X = Mat::of(2, 2, {1.0, 2.0, 3.0, 4.0});
    AttnOut out = attention_forward(X, mean_params(), 2, false);
    for (std::size_t i = 0; i < 2; ++i) {
        CHECK_NEAR(out.Z.at(i, 0), 2.0, 1e-12);
        CHECK_NEAR(out.Z.at(i, 1), 3.0, 1e-12);
        CHECK_NEAR(out.Z.at(i, 2), 5.0, 1e-12);
        CHECK_NEAR(out.Y.at(i, 0), 7.0, 1e-12);
        CHECK_NEAR(out.Y.at(i, 1), 8.0, 1e-12);
    }
}

// A fixed, unremarkable problem: 3 tokens, model width 2, key width 2,
// value width 3, output width 2.
static Mat sample_x() { return Mat::of(3, 2, {0.5, -1.0, 1.5, 0.25, -0.75, 2.0}); }
static AttnParams sample_params() {
    AttnParams p;
    p.Wq = Mat::of(2, 2, {0.3, -0.2, 0.5, 0.7});
    p.Wk = Mat::of(2, 2, {-0.4, 0.6, 0.1, 0.2});
    p.Wv = Mat::of(2, 3, {0.9, -0.3, 0.2, 0.4, 0.8, -0.6});
    p.Wo = Mat::of(3, 2, {0.7, -0.1, 0.2, 0.5, -0.3, 0.6});
    return p;
}
static const Mat kWeight = Mat::of(3, 2, {1.0, -2.0, 0.5, 1.5, -1.0, 0.75});

// L = sum of kWeight * Y, so dL/dY = kWeight.
static double weighted_output(const Mat& X, const AttnParams& p) {
    const AttnOut out = attention_forward(X, p, 3, false);
    double total = 0.0;
    for (std::size_t e = 0; e < out.Y.a.size(); ++e) total += kWeight.a[e] * out.Y.a[e];
    return total;
}

TEST(output_projection_gradient) {
    AttnParams p = sample_params();
    const Mat X = sample_x();
    const AttnGrads g = attention_backward(attention_forward(X, p, 3, false), p, kWeight);
    for (std::size_t e = 0; e < p.Wo.a.size(); ++e) {
        const double keep = p.Wo.a[e];
        p.Wo.a[e] = keep + 1e-5;
        const double up = weighted_output(X, p);
        p.Wo.a[e] = keep - 1e-5;
        const double down = weighted_output(X, p);
        p.Wo.a[e] = keep;
        CHECK_NEAR(g.dWo.a[e], (up - down) / 2e-5, 1e-7);
    }
}

TEST(value_projection_gradient) {
    AttnParams p = sample_params();
    const Mat X = sample_x();
    const AttnGrads g = attention_backward(attention_forward(X, p, 3, false), p, kWeight);
    for (std::size_t e = 0; e < p.Wv.a.size(); ++e) {
        const double keep = p.Wv.a[e];
        p.Wv.a[e] = keep + 1e-5;
        const double up = weighted_output(X, p);
        p.Wv.a[e] = keep - 1e-5;
        const double down = weighted_output(X, p);
        p.Wv.a[e] = keep;
        CHECK_NEAR(g.dWv.a[e], (up - down) / 2e-5, 1e-7);
    }
}

TEST(block_loss_value) {
    AttnParams p = mean_params();
    p.Wo = Mat::of(3, 2, {1.0, 0.0, 0.0, 1.0, 1.0, 1.0});
    const Mat X = Mat::of(2, 2, {1.0, 2.0, 3.0, 4.0});
    // H = X + [[7, 8], [7, 8]] = [[8, 10], [10, 12]].
    BlockResult r = block_loss(X, Mat::of(2, 2, {8.0, 10.0, 10.0, 10.0}), p, 2, false);
    CHECK_NEAR(r.H.at(0, 0), 8.0, 1e-12);
    CHECK_NEAR(r.H.at(1, 1), 12.0, 1e-12);
    CHECK_NEAR(r.loss, 0.5, 1e-12);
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

TEST(rejects_bad_shapes) {
    const Mat X = sample_x();
    const AttnParams p = sample_params();
    int n = 0;
    n += rejects([&] { attention_forward(X, p, 4, false); });
    n += rejects([&] { attention_forward(Mat(3, 3), p, 3, false); });
    n += rejects([&] { masked_softmax(Mat(2, 2), {1, 1, 1}); });
    n += rejects([&] { block_loss(X, Mat(2, 2), p, 3, false); });
    n += rejects([&] { block_loss(X, X, p, 0, false); });
    CHECK_EQ(n, 5);
}

TEST_MAIN

