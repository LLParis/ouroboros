#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include "attention.hpp"
#include "block.hpp"
#include "mini_test.hpp"
#include "softmax.hpp"

// Fixed scrambled values in [-1, 1).
static Mat scrambled(std::size_t r, std::size_t c, std::uint64_t seed) {
    Mat m(r, c);
    std::uint64_t s = seed * 2654435761ULL + 12345;
    for (double& v : m.a) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        v = double((s >> 33) % 2000) / 1000.0 - 1.0;
    }
    return m;
}

// n tokens, model width d, key width k, value width m, output width o.
static AttnParams make_params(std::size_t d, std::size_t k, std::size_t m, std::size_t o) {
    AttnParams p;
    p.Wq = scrambled(d, k, 1);
    p.Wk = scrambled(d, k, 2);
    p.Wv = scrambled(d, m, 3);
    p.Wo = scrambled(m, o, 4);
    return p;
}

// Central differences of loss() with respect to every entry of M.
template <class Loss>
static Mat numeric_grad(Mat& M, Loss loss) {
    Mat g(M.rows, M.cols);
    for (std::size_t e = 0; e < M.a.size(); ++e) {
        const double keep = M.a[e];
        M.a[e] = keep + 1e-5;
        const double up = loss();
        M.a[e] = keep - 1e-5;
        const double down = loss();
        M.a[e] = keep;
        g.a[e] = (up - down) / 2e-5;
    }
    return g;
}

static void expect_close(const Mat& got, const Mat& want, double eps) {
    CHECK_EQ(got.rows, want.rows);
    CHECK_EQ(got.cols, want.cols);
    for (std::size_t e = 0; e < want.a.size(); ++e) CHECK_NEAR(got.a[e], want.a[e], eps);
}

static double dot(const Mat& A, const Mat& B) {
    double total = 0.0;
    for (std::size_t e = 0; e < A.a.size(); ++e) total += A.a[e] * B.a[e];
    return total;
}

TEST(softmax_large_scores_stay_finite) {
    const double e1 = std::exp(-1.0);
    Mat P = masked_softmax(Mat::of(3, 3, {10000.0, 9999.0, -10000.0, -10000.0, -10000.0, -10001.0, 800.0, 0.0, 800.0}),
                           {1, 1, 1, 1, 1, 1, 1, 1, 1});
    CHECK_NEAR(P.at(0, 0), 1.0 / (1.0 + e1), 1e-12);
    CHECK_NEAR(P.at(0, 1), e1 / (1.0 + e1), 1e-12);
    CHECK_NEAR(P.at(0, 2), 0.0, 1e-12);
    CHECK_NEAR(P.at(1, 0), 1.0 / (2.0 + e1), 1e-12);
    CHECK_NEAR(P.at(1, 1), 1.0 / (2.0 + e1), 1e-12);
    CHECK_NEAR(P.at(1, 2), e1 / (2.0 + e1), 1e-12);
    CHECK_NEAR(P.at(2, 0), 0.5, 1e-12);
    CHECK_NEAR(P.at(2, 1), 0.0, 1e-12);
    CHECK_NEAR(P.at(2, 2), 0.5, 1e-12);
}

TEST(softmax_ignores_values_at_masked_positions) {
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double e = std::exp(1.0);
    Mat P = masked_softmax(Mat::of(3, 3, {nan, 1.0, 0.0, inf, 2.0, 2.0, -5000.0, 1e300, -5001.0}),
                           {0, 1, 1, 0, 1, 1, 1, 0, 1});
    CHECK_EQ(P.at(0, 0), 0.0);
    CHECK_NEAR(P.at(0, 1), e / (e + 1.0), 1e-12);
    CHECK_NEAR(P.at(0, 2), 1.0 / (e + 1.0), 1e-12);
    CHECK_EQ(P.at(1, 0), 0.0);
    CHECK_NEAR(P.at(1, 1), 0.5, 1e-12);
    CHECK_NEAR(P.at(1, 2), 0.5, 1e-12);
    CHECK_NEAR(P.at(2, 0), e / (e + 1.0), 1e-12);
    CHECK_EQ(P.at(2, 1), 0.0);
    CHECK_NEAR(P.at(2, 2), 1.0 / (e + 1.0), 1e-12);
    Mat none = masked_softmax(Mat::of(1, 2, {nan, 3.0}), {0, 0});
    CHECK_EQ(none.at(0, 0), 0.0);
    CHECK_EQ(none.at(0, 1), 0.0);
}

TEST(softmax_backward_matches_finite_differences) {
    Mat S = scrambled(3, 4, 11);
    const Mat G = scrambled(3, 4, 12);
    const std::vector<char> allowed{1, 1, 1, 1, 1, 0, 1, 1, 0, 0, 1, 0};
    const Mat D = softmax_backward(masked_softmax(S, allowed), G);
    const Mat want = numeric_grad(S, [&] { return dot(G, masked_softmax(S, allowed)); });
    expect_close(D, want, 1e-7);
    CHECK_EQ(D.at(1, 1), 0.0);
    CHECK_NEAR(D.at(2, 2), 0.0, 1e-15);
}

TEST(scores_scale_with_the_key_width) {
    // d = 2, k = 4: S(i, j) = Q_i . K_j / 2.
    AttnParams p;
    p.Wq = Mat::of(2, 4, {1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 0.0});
    p.Wk = Mat::of(2, 4, {1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0});
    p.Wv = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    p.Wo = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    const Mat X = Mat::of(2, 2, {1.0, 0.0, 0.0, 1.0});
    AttnOut out = attention_forward(X, p, 2, false);
    // Q K^T = [[2, 0], [0, 0]], so S = [[1, 0], [0, 0]].
    const double e = std::exp(1.0);
    CHECK_NEAR(out.A.at(0, 0), e / (e + 1.0), 1e-12);
    CHECK_NEAR(out.A.at(0, 1), 1.0 / (e + 1.0), 1e-12);
    CHECK_NEAR(out.A.at(1, 0), 0.5, 1e-12);
    CHECK_NEAR(out.A.at(1, 1), 0.5, 1e-12);
    // d = 4, k = 1: no scaling at all.
    AttnParams q;
    q.Wq = Mat::of(4, 1, {2.0, 0.0, 0.0, 0.0});
    q.Wk = Mat::of(4, 1, {1.0, 0.0, 0.0, 0.0});
    q.Wv = Mat::of(4, 1, {1.0, 1.0, 1.0, 1.0});
    q.Wo = Mat::of(1, 1, {1.0});
    AttnOut wide = attention_forward(Mat::of(2, 4, {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0}), q, 2, false);
    CHECK_NEAR(wide.A.at(0, 0), e * e / (e * e + 1.0), 1e-12);
    CHECK_NEAR(wide.A.at(1, 0), 0.5, 1e-12);
}

TEST(padding_is_never_attended_without_causal_mask) {
    const AttnParams p = make_params(3, 2, 3, 2);
    const Mat X = scrambled(5, 3, 21);
    AttnOut out = attention_forward(X, p, 3, false);
    for (std::size_t i = 0; i < 5; ++i) {
        double row = 0.0;
        for (std::size_t j = 0; j < 5; ++j) {
            row += out.A.at(i, j);
            if (i >= 3 || j >= 3) CHECK_EQ(out.A.at(i, j), 0.0);
        }
        CHECK_NEAR(row, i < 3 ? 1.0 : 0.0, 1e-12);
    }
    for (std::size_t i = 3; i < 5; ++i)
        for (std::size_t c = 0; c < 2; ++c) CHECK_EQ(out.Y.at(i, c), 0.0);
    // The real tokens must not depend on what the padding rows hold.
    Mat X2 = X;
    for (std::size_t c = 0; c < 3; ++c) {
        X2.at(3, c) = 100.0 + double(c);
        X2.at(4, c) = -55.0;
    }
    AttnOut other = attention_forward(X2, p, 3, false);
    expect_close(other.Y, out.Y, 1e-12);
    // And they equal the result for the three real tokens alone.
    Mat head(3, 3);
    for (std::size_t e = 0; e < 9; ++e) head.a[e] = X.a[e];
    AttnOut alone = attention_forward(head, p, 3, false);
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t c = 0; c < 2; ++c) CHECK_NEAR(out.Y.at(i, c), alone.Y.at(i, c), 1e-12);
}

TEST(causal_mask_with_padding) {
    const AttnParams p = make_params(3, 2, 3, 2);
    const Mat X = scrambled(4, 3, 22);
    AttnOut out = attention_forward(X, p, 3, true);
    for (std::size_t i = 0; i < 4; ++i) {
        double row = 0.0;
        for (std::size_t j = 0; j < 4; ++j) {
            row += out.A.at(i, j);
            if (i >= 3 || j > i) CHECK_EQ(out.A.at(i, j), 0.0);
            if (i < 3 && j <= i) CHECK(out.A.at(i, j) > 0.0);
        }
        CHECK_NEAR(row, i < 3 ? 1.0 : 0.0, 1e-12);
    }
    CHECK_NEAR(out.A.at(0, 0), 1.0, 1e-12);
    AttnOut empty = attention_forward(X, p, 0, true);
    for (double v : empty.A.a) CHECK_EQ(v, 0.0);
    for (double v : empty.Y.a) CHECK_EQ(v, 0.0);
}

// L = sum of W * Y for a fixed weight W.
struct Probe {
    Mat X;
    AttnParams p;
    Mat W;
    std::size_t n_valid;
    bool causal;
    double loss() const { return dot(W, attention_forward(X, p, n_valid, causal).Y); }
    AttnGrads grads() const { return attention_backward(attention_forward(X, p, n_valid, causal), p, W); }
};

static Probe make_probe(std::size_t n, std::size_t n_valid, bool causal) {
    Probe pr;
    pr.X = scrambled(n, 3, 31);
    pr.p = make_params(3, 2, 4, 3);
    pr.W = scrambled(n, 3, 32);
    pr.n_valid = n_valid;
    pr.causal = causal;
    return pr;
}

TEST(query_and_key_gradients_match_finite_differences) {
    Probe pr = make_probe(4, 4, false);
    const AttnGrads g = pr.grads();
    expect_close(g.dWq, numeric_grad(pr.p.Wq, [&] { return pr.loss(); }), 1e-7);
    expect_close(g.dWk, numeric_grad(pr.p.Wk, [&] { return pr.loss(); }), 1e-7);
}

TEST(value_and_output_gradients_match_finite_differences) {
    Probe pr = make_probe(4, 4, false);
    const AttnGrads g = pr.grads();
    expect_close(g.dWv, numeric_grad(pr.p.Wv, [&] { return pr.loss(); }), 1e-7);
    expect_close(g.dWo, numeric_grad(pr.p.Wo, [&] { return pr.loss(); }), 1e-7);
}

TEST(input_gradient_matches_finite_differences) {
    Probe pr = make_probe(4, 4, false);
    const AttnGrads g = pr.grads();
    expect_close(g.dX, numeric_grad(pr.X, [&] { return pr.loss(); }), 1e-7);
}

TEST(gradients_with_causal_mask_and_padding) {
    Probe pr = make_probe(5, 3, true);
    const AttnGrads g = pr.grads();
    expect_close(g.dX, numeric_grad(pr.X, [&] { return pr.loss(); }), 1e-7);
    expect_close(g.dWq, numeric_grad(pr.p.Wq, [&] { return pr.loss(); }), 1e-7);
    expect_close(g.dWk, numeric_grad(pr.p.Wk, [&] { return pr.loss(); }), 1e-7);
    expect_close(g.dWv, numeric_grad(pr.p.Wv, [&] { return pr.loss(); }), 1e-7);
    expect_close(g.dWo, numeric_grad(pr.p.Wo, [&] { return pr.loss(); }), 1e-7);
    for (std::size_t i = 3; i < 5; ++i)
        for (std::size_t c = 0; c < 3; ++c) CHECK_EQ(g.dX.at(i, c), 0.0);
}

TEST(block_loss_counts_real_tokens_only) {
    AttnParams p;
    p.Wq = Mat::of(2, 1, {0.0, 0.0});
    p.Wk = Mat::of(2, 1, {1.0, -1.0});
    p.Wv = Mat::of(2, 3, {1.0, 0.0, 1.0, 0.0, 1.0, 1.0});
    p.Wo = Mat::of(3, 2, {1.0, 0.0, 0.0, 1.0, 1.0, 1.0});
    // Real tokens [1, 2] and [3, 4]; one padding row. Y rows are [7, 8].
    const Mat X = Mat::of(3, 2, {1.0, 2.0, 3.0, 4.0, 50.0, 60.0});
    const Mat T = Mat::of(3, 2, {8.0, 10.0, 10.0, 10.0, 0.0, 0.0});
    BlockResult r = block_loss(X, T, p, 2, false);
    CHECK_NEAR(r.loss, 0.5, 1e-12);
    CHECK_NEAR(r.H.at(1, 1), 12.0, 1e-12);
    CHECK_NEAR(r.H.at(2, 0), 50.0, 1e-12);
    CHECK_NEAR(r.H.at(2, 1), 60.0, 1e-12);
    BlockResult one = block_loss(X, T, p, 1, true);
    // A single real token attends to itself: Y row is [1 + 3, 2 + 3] = [4, 5].
    CHECK_NEAR(one.H.at(0, 0), 5.0, 1e-12);
    CHECK_NEAR(one.H.at(0, 1), 7.0, 1e-12);
    CHECK_NEAR(one.loss, (9.0 + 9.0) / 4.0, 1e-12);
}

TEST(block_gradients_match_finite_differences) {
    for (int variant = 0; variant < 2; ++variant) {
        const std::size_t n = 4, n_valid = variant == 0 ? 4 : 3;
        const bool causal = variant == 1;
        Mat X = scrambled(n, 3, 41);
        const Mat T = scrambled(n, 3, 42);
        AttnParams p = make_params(3, 2, 4, 3);
        const BlockResult r = block_loss(X, T, p, n_valid, causal);
        auto loss = [&] { return block_loss(X, T, p, n_valid, causal).loss; };
        expect_close(r.grads.dX, numeric_grad(X, loss), 1e-7);
        expect_close(r.grads.dWq, numeric_grad(p.Wq, loss), 1e-7);
        expect_close(r.grads.dWk, numeric_grad(p.Wk, loss), 1e-7);
        expect_close(r.grads.dWv, numeric_grad(p.Wv, loss), 1e-7);
        expect_close(r.grads.dWo, numeric_grad(p.Wo, loss), 1e-7);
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
    const Mat X = scrambled(3, 3, 51);
    const AttnParams p = make_params(3, 2, 4, 3);
    int n = 0;
    n += rejects([&] { attention_forward(X, p, 4, false); });
    n += rejects([&] { attention_forward(Mat(0, 3), p, 0, false); });
    n += rejects([&] { attention_forward(scrambled(3, 2, 1), p, 3, false); });
    {
        AttnParams q = p;
        q.Wk = scrambled(3, 3, 5);
        n += rejects([&] { attention_forward(X, q, 3, false); });
        q = p;
        q.Wo = scrambled(3, 3, 5);
        n += rejects([&] { attention_forward(X, q, 3, false); });
        q = p;
        q.Wq = Mat(3, 0);
        q.Wk = Mat(3, 0);
        n += rejects([&] { attention_forward(X, q, 3, false); });
    }
    n += rejects([&] { attention_backward(attention_forward(X, p, 3, false), p, Mat(3, 2)); });
    n += rejects([&] { masked_softmax(Mat(2, 2), {1, 1, 1, 1, 1}); });
    n += rejects([&] { softmax_backward(Mat(2, 2), Mat(2, 3)); });
    n += rejects([&] { block_loss(X, scrambled(3, 2, 1), p, 3, false); });
    n += rejects([&] { block_loss(X, X, p, 0, false); });
    n += rejects([&] { block_loss(X, X, make_params(3, 2, 4, 2), 3, false); });
    CHECK_EQ(n, 12);
    // n_valid == 0 is fine for the attention itself.
    AttnOut empty = attention_forward(X, p, 0, false);
    CHECK_EQ(empty.Y.rows, std::size_t(3));
}

TEST_MAIN

