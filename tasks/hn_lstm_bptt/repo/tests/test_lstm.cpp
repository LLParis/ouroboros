#include "lstm_cell.hpp"
#include "lstm_seq.hpp"
#include "mini_test.hpp"
#include "seq_loss.hpp"

static void fill(std::vector<double>& v, double phase) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = 0.7 * std::sin(1.9 * double(i) + phase);
}

static LstmParams seeded(std::size_t input, std::size_t hidden) {
    LstmParams p(input, hidden);
    fill(p.w.v, 0.3);
    fill(p.b, 1.2);
    return p;
}

// sum of lstm_forward(...) .* weight
static double seq_loss(const LstmParams& p, const Seq& x, const Grid& h0, const Grid& c0, const Seq& weight) {
    SeqCache cache;
    const Seq out = lstm_forward(p, x, {}, h0, c0, cache);
    double sum = 0.0;
    for (std::size_t i = 0; i < out.v.size(); ++i) sum += out.v[i] * weight.v[i];
    return sum;
}

TEST(cell_forward_hand_values) {
    LstmParams p(1, 1);
    p.w(2, 0) = 1.0;   // candidate reads x
    p.b[3] = 100.0;    // output gate fully open
    const double x = 0.8;
    std::vector<double> h, c;
    CellCache cache;
    cell_forward(p, &x, {0.3}, {0.4}, h, c, cache);
    const double want_c = 0.5 * 0.4 + 0.5 * std::tanh(0.8);
    CHECK_NEAR(c[0], want_c, 1e-12);
    CHECK_NEAR(h[0], std::tanh(want_c), 1e-12);
}

TEST(cell_closed_input_gate_keeps_the_cell) {
    LstmParams p(1, 1);
    p.b[0] = -100.0;  // input gate closed
    p.b[1] = 100.0;   // forget gate open
    const double x = 2.0;
    std::vector<double> h, c;
    CellCache cache;
    cell_forward(p, &x, {0.1}, {-0.6}, h, c, cache);
    CHECK_NEAR(c[0], -0.6, 1e-12);
    CHECK_NEAR(h[0], 0.5 * std::tanh(-0.6), 1e-12);
}

TEST(sequence_chains_the_cell) {
    LstmParams p = seeded(2, 2);
    Seq x(2, 1, 2);
    fill(x.v, 0.5);
    Grid h0(1, 2), c0(1, 2);
    h0.v = {0.2, -0.1};
    c0.v = {0.3, 0.4};
    SeqCache cache;
    Seq out = lstm_forward(p, x, {}, h0, c0, cache);
    std::vector<double> h1, c1, h2, c2;
    CellCache scratch;
    cell_forward(p, &x.v[0], h0.v, c0.v, h1, c1, scratch);
    cell_forward(p, &x.v[2], h1, c1, h2, c2, scratch);
    CHECK_NEAR(out.at(0, 0, 1), h1[1], 1e-12);
    CHECK_NEAR(out.at(1, 0, 0), h2[0], 1e-12);
    CHECK_NEAR(out.at(1, 0, 1), h2[1], 1e-12);
}

TEST(loss_over_full_sequences) {
    Seq h(2, 1, 2), target(2, 1, 2);
    h.v = {1.0, 2.0, 3.0, 4.0};
    target.v = {0.0, 2.0, 5.0, 4.0};
    SeqLoss l = masked_mse(h, target, {});
    CHECK_NEAR(l.loss, 1.25, 1e-12);
    CHECK_NEAR(l.dh.v[0], 0.5, 1e-12);
    CHECK_NEAR(l.dh.v[2], -1.0, 1e-12);
    CHECK_NEAR(l.dh.v[1], 0.0, 1e-12);
}

TEST(single_step_gradients) {
    LstmParams p = seeded(2, 2);
    Seq x(1, 1, 2), weight(1, 1, 2);
    fill(x.v, 0.5);
    fill(weight.v, 2.0);
    Grid h0(1, 2), c0(1, 2);
    h0.v = {0.2, -0.1};
    c0.v = {0.3, 0.4};
    SeqCache cache;
    lstm_forward(p, x, {}, h0, c0, cache);
    const SeqGrads g = lstm_backward(p, cache, weight);
    for (std::size_t i = 0; i < x.v.size(); ++i) {
        Seq up = x, down = x;
        up.v[i] += 1e-5;
        down.v[i] -= 1e-5;
        CHECK_NEAR(g.dx.v[i], (seq_loss(p, up, h0, c0, weight) - seq_loss(p, down, h0, c0, weight)) / 2e-5, 1e-7);
    }
}

TEST(input_gradients_through_time) {
    LstmParams p = seeded(2, 2);
    Seq x(3, 1, 2), weight(3, 1, 2);
    fill(x.v, 0.5);
    fill(weight.v, 2.0);
    Grid h0(1, 2), c0(1, 2);
    SeqCache cache;
    lstm_forward(p, x, {}, h0, c0, cache);
    const SeqGrads g = lstm_backward(p, cache, weight);
    for (std::size_t i = 0; i < x.v.size(); ++i) {
        Seq up = x, down = x;
        up.v[i] += 1e-5;
        down.v[i] -= 1e-5;
        CHECK_NEAR(g.dx.v[i], (seq_loss(p, up, h0, c0, weight) - seq_loss(p, down, h0, c0, weight)) / 2e-5, 1e-7);
    }
}

TEST(weight_gradients_through_time) {
    LstmParams p = seeded(2, 2);
    Seq x(3, 1, 2), weight(3, 1, 2);
    fill(x.v, 0.5);
    fill(weight.v, 2.0);
    Grid h0(1, 2), c0(1, 2);
    SeqCache cache;
    lstm_forward(p, x, {}, h0, c0, cache);
    lstm_backward(p, cache, weight);
    for (std::size_t i = 0; i < p.w.v.size(); ++i) {
        const double keep = p.w.v[i];
        p.w.v[i] = keep + 1e-5;
        const double up = seq_loss(p, x, h0, c0, weight);
        p.w.v[i] = keep - 1e-5;
        const double down = seq_loss(p, x, h0, c0, weight);
        p.w.v[i] = keep;
        CHECK_NEAR(p.dw.v[i], (up - down) / 2e-5, 1e-7);
    }
}

TEST_MAIN
