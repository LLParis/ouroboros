#include <functional>
#include <stdexcept>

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

static double sig(double a) { return 1.0 / (1.0 + std::exp(-a)); }

// One step, written out from the two headers. h and c are updated in place.
static void ref_step(const LstmParams& p, const double* x, std::vector<double>& h, std::vector<double>& c) {
    const std::size_t I = p.input, H = p.hidden;
    std::vector<double> a(4 * H);
    for (std::size_t r = 0; r < 4 * H; ++r) {
        a[r] = p.b[r];
        for (std::size_t k = 0; k < I; ++k) a[r] += p.w(r, k) * x[k];
        for (std::size_t k = 0; k < H; ++k) a[r] += p.w(r, I + k) * h[k];
    }
    for (std::size_t k = 0; k < H; ++k) {
        c[k] = sig(a[H + k]) * c[k] + sig(a[k]) * std::tanh(a[2 * H + k]);
        h[k] = sig(a[3 * H + k]) * std::tanh(c[k]);
    }
}

static Seq ref_forward(const LstmParams& p, const Seq& x, const std::vector<std::size_t>& lengths, const Grid& h0,
                       const Grid& c0) {
    Seq out(x.T, x.B, p.hidden);
    for (std::size_t b = 0; b < x.B; ++b) {
        std::vector<double> h(p.hidden), c(p.hidden);
        for (std::size_t k = 0; k < p.hidden; ++k) {
            h[k] = h0(b, k);
            c[k] = c0(b, k);
        }
        for (std::size_t t = 0; t < x.T; ++t) {
            if (lengths.empty() || t < lengths[b]) ref_step(p, &x.v[x.flat(t, b, 0)], h, c);
            for (std::size_t k = 0; k < p.hidden; ++k) out.at(t, b, k) = h[k];
        }
    }
    return out;
}

static double numeric(double* slot, const std::function<double()>& loss) {
    const double keep = *slot;
    *slot = keep + 1e-5;
    const double up = loss();
    *slot = keep - 1e-5;
    const double down = loss();
    *slot = keep;
    return (up - down) / 2e-5;
}

struct Setup {
    LstmParams p;
    Seq x, weight;
    Grid h0, c0;
    std::vector<std::size_t> lengths;
    Setup(std::size_t T, std::size_t B, std::size_t I, std::size_t H, std::vector<std::size_t> lens)
        : p(seeded(I, H)), x(T, B, I), weight(T, B, H), h0(B, H), c0(B, H), lengths(std::move(lens)) {
        fill(x.v, 0.5);
        fill(weight.v, 2.0);
        fill(h0.v, 0.9);
        fill(c0.v, 1.6);
    }
};

static void check_sequence_gradients(Setup s) {
    SeqCache cache;
    lstm_forward(s.p, s.x, s.lengths, s.h0, s.c0, cache);
    const SeqGrads g = lstm_backward(s.p, cache, s.weight);
    auto loss = [&] {
        const Seq out = ref_forward(s.p, s.x, s.lengths, s.h0, s.c0);
        double sum = 0.0;
        for (std::size_t i = 0; i < out.v.size(); ++i) sum += out.v[i] * s.weight.v[i];
        return sum;
    };
    for (std::size_t i = 0; i < s.x.v.size(); ++i) CHECK_NEAR(g.dx.v[i], numeric(&s.x.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < s.h0.v.size(); ++i) CHECK_NEAR(g.dh0.v[i], numeric(&s.h0.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < s.c0.v.size(); ++i) CHECK_NEAR(g.dc0.v[i], numeric(&s.c0.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < s.p.w.v.size(); ++i) CHECK_NEAR(s.p.dw.v[i], numeric(&s.p.w.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < s.p.b.size(); ++i) CHECK_NEAR(s.p.db[i], numeric(&s.p.b[i], loss), 1e-7);
}

TEST(cell_matches_reference_with_more_inputs_than_states) {
    LstmParams p = seeded(3, 2);
    const std::vector<double> x{0.4, -0.9, 1.3};
    std::vector<double> h{0.2, -0.5}, c{0.7, 0.1}, got_h, got_c;
    CellCache cache;
    cell_forward(p, x.data(), h, c, got_h, got_c, cache);
    ref_step(p, x.data(), h, c);
    for (std::size_t k = 0; k < 2; ++k) {
        CHECK_NEAR(got_h[k], h[k], 1e-12);
        CHECK_NEAR(got_c[k], c[k], 1e-12);
    }
}

TEST(cell_gradients_with_more_inputs_than_states) {
    LstmParams p = seeded(4, 2);
    std::vector<double> x{0.4, -0.9, 1.3, 0.2}, h{0.2, -0.5}, c{0.7, 0.1};
    const std::vector<double> dh{0.6, -1.1}, dc{0.3, 0.8};
    std::vector<double> out_h, out_c, dx, dh_prev, dc_prev;
    CellCache cache;
    cell_forward(p, x.data(), h, c, out_h, out_c, cache);
    cell_backward(p, cache, dh, dc, dx, dh_prev, dc_prev);
    auto loss = [&] {
        std::vector<double> hh = h, cc = c;
        ref_step(p, x.data(), hh, cc);
        return dh[0] * hh[0] + dh[1] * hh[1] + dc[0] * cc[0] + dc[1] * cc[1];
    };
    for (std::size_t k = 0; k < 4; ++k) CHECK_NEAR(dx[k], numeric(&x[k], loss), 1e-7);
    for (std::size_t k = 0; k < 2; ++k) {
        CHECK_NEAR(dh_prev[k], numeric(&h[k], loss), 1e-7);
        CHECK_NEAR(dc_prev[k], numeric(&c[k], loss), 1e-7);
    }
    for (std::size_t i = 0; i < p.w.v.size(); ++i) CHECK_NEAR(p.dw.v[i], numeric(&p.w.v[i], loss), 1e-7);
    for (std::size_t i = 0; i < p.b.size(); ++i) CHECK_NEAR(p.db[i], numeric(&p.b[i], loss), 1e-7);
}

TEST(padding_steps_carry_the_state) {
    Setup s(5, 3, 3, 2, {2, 5, 0});
    SeqCache cache;
    const Seq out = lstm_forward(s.p, s.x, s.lengths, s.h0, s.c0, cache);
    const Seq want = ref_forward(s.p, s.x, s.lengths, s.h0, s.c0);
    for (std::size_t i = 0; i < out.v.size(); ++i) CHECK_NEAR(out.v[i], want.v[i], 1e-12);
    for (std::size_t t = 2; t < 5; ++t) {
        for (std::size_t k = 0; k < 2; ++k) CHECK_EQ(out.at(t, 0, k), out.at(1, 0, k));
    }
    for (std::size_t t = 0; t < 5; ++t) {
        for (std::size_t k = 0; k < 2; ++k) CHECK_EQ(out.at(t, 2, k), s.h0(2, k));
    }
}

TEST(each_batch_element_uses_its_own_initial_state) {
    Setup s(3, 3, 3, 2, {});
    SeqCache cache;
    const Seq out = lstm_forward(s.p, s.x, {}, s.h0, s.c0, cache);
    const Seq want = ref_forward(s.p, s.x, {}, s.h0, s.c0);
    for (std::size_t i = 0; i < out.v.size(); ++i) CHECK_NEAR(out.v[i], want.v[i], 1e-12);
}

TEST(sequence_gradients_full_batch) {
    check_sequence_gradients(Setup(4, 2, 3, 2, {}));
}

TEST(sequence_gradients_long_single_sequence) {
    check_sequence_gradients(Setup(7, 1, 4, 3, {}));
}

TEST(sequence_gradients_with_padding) {
    check_sequence_gradients(Setup(5, 3, 3, 2, {2, 5, 0}));
    check_sequence_gradients(Setup(4, 2, 4, 3, {1, 3}));
}

TEST(padding_steps_have_zero_input_gradient) {
    Setup s(4, 2, 3, 2, {1, 3});
    SeqCache cache;
    lstm_forward(s.p, s.x, s.lengths, s.h0, s.c0, cache);
    const SeqGrads g = lstm_backward(s.p, cache, s.weight);
    for (std::size_t t = 1; t < 4; ++t) {
        for (std::size_t k = 0; k < 3; ++k) CHECK_EQ(g.dx.at(t, 0, k), 0.0);
    }
    for (std::size_t k = 0; k < 3; ++k) CHECK_EQ(g.dx.at(3, 1, k), 0.0);
    double mass = 0.0;
    for (std::size_t k = 0; k < 3; ++k) mass += std::fabs(g.dx.at(0, 0, k)) + std::fabs(g.dx.at(2, 1, k));
    CHECK(mass > 1e-3);
}

TEST(parameter_gradients_accumulate) {
    Setup s(3, 1, 3, 2, {});
    SeqCache cache;
    lstm_forward(s.p, s.x, {}, s.h0, s.c0, cache);
    lstm_backward(s.p, cache, s.weight);
    const std::vector<double> once = s.p.dw.v, once_b = s.p.db;
    lstm_backward(s.p, cache, s.weight);
    for (std::size_t i = 0; i < once.size(); ++i) CHECK_NEAR(s.p.dw.v[i], 2.0 * once[i], 1e-12);
    for (std::size_t i = 0; i < once_b.size(); ++i) CHECK_NEAR(s.p.db[i], 2.0 * once_b[i], 1e-12);
    s.p.zero_grad();
    for (double g : s.p.dw.v) CHECK_EQ(g, 0.0);
}

TEST(loss_counts_only_real_entries) {
    Seq h(3, 2, 1), target(3, 2, 1);
    h.v = {1.0, 2.0, 3.0, 4.0, 50.0, 6.0};
    target.v = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    // element 0 has steps 0 and 1 (values 1, 3); element 1 has all three (2, 4, 6).
    SeqLoss l = masked_mse(h, target, {2, 3});
    CHECK_NEAR(l.loss, (1.0 + 9.0 + 4.0 + 16.0 + 36.0) / 5.0, 1e-12);
    CHECK_NEAR(l.dh.at(0, 0, 0), 2.0 / 5.0, 1e-12);
    CHECK_NEAR(l.dh.at(2, 1, 0), 12.0 / 5.0, 1e-12);
    CHECK_EQ(l.dh.at(2, 0, 0), 0.0);
}

TEST(loss_gradient_matches_finite_differences) {
    Seq h(4, 3, 2), target(4, 3, 2);
    fill(h.v, 0.1);
    fill(target.v, 1.4);
    const std::vector<std::size_t> lengths{4, 1, 2};
    const SeqLoss l = masked_mse(h, target, lengths);
    for (std::size_t i = 0; i < h.v.size(); ++i) {
        CHECK_NEAR(l.dh.v[i], numeric(&h.v[i], [&] { return masked_mse(h, target, lengths).loss; }), 1e-8);
    }
    for (std::size_t t = 1; t < 4; ++t) {
        CHECK_EQ(l.dh.at(t, 1, 0), 0.0);
        CHECK_EQ(l.dh.at(t, 1, 1), 0.0);
    }
}

TEST(training_gradient_of_the_masked_loss) {
    Setup s(5, 3, 3, 2, {3, 5, 1});
    Seq target(5, 3, 2);
    fill(target.v, 0.8);
    SeqCache cache;
    const Seq out = lstm_forward(s.p, s.x, s.lengths, s.h0, s.c0, cache);
    const SeqLoss l = masked_mse(out, target, s.lengths);
    lstm_backward(s.p, cache, l.dh);
    auto loss = [&] {
        const Seq o = ref_forward(s.p, s.x, s.lengths, s.h0, s.c0);
        double sum = 0.0, count = 0.0;
        for (std::size_t b = 0; b < 3; ++b)
            for (std::size_t t = 0; t < s.lengths[b]; ++t)
                for (std::size_t k = 0; k < 2; ++k) {
                    const double d = o.at(t, b, k) - target.at(t, b, k);
                    sum += d * d;
                    count += 1.0;
                }
        return sum / count;
    };
    CHECK_NEAR(l.loss, loss(), 1e-12);
    for (std::size_t i = 0; i < s.p.w.v.size(); ++i) CHECK_NEAR(s.p.dw.v[i], numeric(&s.p.w.v[i], loss), 1e-7);
}

TEST(no_real_entries_at_all) {
    Setup s(3, 2, 3, 2, {0, 0});
    SeqCache cache;
    const Seq out = lstm_forward(s.p, s.x, s.lengths, s.h0, s.c0, cache);
    for (std::size_t t = 0; t < 3; ++t)
        for (std::size_t b = 0; b < 2; ++b)
            for (std::size_t k = 0; k < 2; ++k) CHECK_EQ(out.at(t, b, k), s.h0(b, k));
    Seq target(3, 2, 2);
    const SeqLoss l = masked_mse(out, target, s.lengths);
    CHECK_EQ(l.loss, 0.0);
    for (double g : l.dh.v) CHECK_EQ(g, 0.0);
    const SeqGrads g = lstm_backward(s.p, cache, s.weight);
    for (std::size_t b = 0; b < 2; ++b) {
        for (std::size_t k = 0; k < 2; ++k) {
            CHECK_NEAR(g.dh0(b, k), s.weight.at(0, b, k) + s.weight.at(1, b, k) + s.weight.at(2, b, k), 1e-12);
            CHECK_EQ(g.dc0(b, k), 0.0);
        }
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
    int n = 0;
    n += rejects([] { LstmParams p(0, 2); });
    n += rejects([] { LstmParams p(2, 0); });
    LstmParams p(3, 2);
    SeqCache cache;
    Grid h0(2, 2), c0(2, 2);
    n += rejects([&] { lstm_forward(p, Seq(2, 2, 4), {}, h0, c0, cache); });
    n += rejects([&] { lstm_forward(p, Seq(2, 2, 3), {}, Grid(1, 2), c0, cache); });
    n += rejects([&] { lstm_forward(p, Seq(2, 2, 3), {}, h0, Grid(2, 3), cache); });
    n += rejects([&] { lstm_forward(p, Seq(2, 2, 3), {1}, h0, c0, cache); });
    n += rejects([&] { lstm_forward(p, Seq(2, 2, 3), {1, 3}, h0, c0, cache); });
    lstm_forward(p, Seq(2, 2, 3), {}, h0, c0, cache);
    n += rejects([&] { lstm_backward(p, cache, Seq(2, 2, 3)); });
    n += rejects([&] { lstm_backward(p, cache, Seq(3, 2, 2)); });
    n += rejects([] { masked_mse(Seq(2, 2, 2), Seq(2, 2, 3), {}); });
    n += rejects([] { masked_mse(Seq(2, 2, 2), Seq(2, 2, 2), {1}); });
    n += rejects([] { masked_mse(Seq(2, 2, 2), Seq(2, 2, 2), {1, 3}); });
    CHECK_EQ(n, 12);
}

TEST_MAIN
