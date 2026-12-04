#include "controller.hpp"
#include "integrate.hpp"
#include "mini_test.hpp"
#include "rk_step.hpp"

static const Rhs decay = [](double, const State& y, State& d) { d[0] = -y[0]; };
static const Rhs spin = [](double, const State& y, State& d) {
    d[0] = -y[1];
    d[1] = y[0];
};

TEST(step_is_exact_for_a_parabola) {
    const Rhs slope = [](double t, const State&, State& d) { d[0] = 2.0 * t; };
    State k1(1);
    slope(1.0, {1.0}, k1);
    StepResult r = bs23_step(slope, 1.0, {1.0}, 0.5, k1);
    CHECK_NEAR(r.y_new[0], 2.25, 1e-14);
    CHECK_NEAR(r.error[0], 0.0, 1e-14);
    CHECK_NEAR(r.k_last[0], 3.0, 1e-14);
}

TEST(step_has_third_order_accuracy) {
    State k1(1);
    decay(0.0, {1.0}, k1);
    StepResult r = bs23_step(decay, 0.0, {1.0}, 0.1, k1);
    CHECK_NEAR(r.y_new[0], std::exp(-0.1), 1e-5);
    CHECK(std::fabs(r.error[0]) < 1e-3);
    CHECK(std::fabs(r.error[0]) > 1e-6);
}

TEST(error_norm_by_hand) {
    const Tolerances tol{1e-6, 1e-6};
    const double norm = error_norm({3e-6, 4e-6}, {1.0, 2.0}, {1.0, 2.0}, tol);
    CHECK_NEAR(norm, std::sqrt((1.5 * 1.5 + (4.0 / 3.0) * (4.0 / 3.0)) / 2.0), 1e-9);
}

TEST(decide_accepts_and_rejects) {
    const StepPolicy policy;
    Decision grow = decide(0.001, false, policy);
    CHECK(grow.accept);
    CHECK_NEAR(grow.factor, 5.0, 1e-12);
    Decision keep = decide(1.0, false, policy);
    CHECK(keep.accept);
    CHECK_NEAR(keep.factor, 0.9, 1e-12);
    Decision shrink = decide(8.0, false, policy);
    CHECK(!shrink.accept);
    CHECK_NEAR(shrink.factor, 0.45, 1e-12);
}

TEST(decay_lands_exactly_on_the_end_time) {
    Options opt;
    opt.tol = {1e-7, 1e-10};
    Solution s = integrate(decay, 0.0, {1.0}, 2.0, opt);
    CHECK_EQ(s.t, 2.0);
    CHECK_NEAR(s.y[0], std::exp(-2.0), 1e-5);
    CHECK(s.accepted > 0);
}

TEST(rotation_stays_accurate) {
    Options opt;
    opt.tol = {1e-8, 1e-10};
    Solution s = integrate(spin, 0.0, {1.0, 0.0}, 10.0, opt);
    CHECK_NEAR(s.y[0], std::cos(10.0), 1e-4);
    CHECK_NEAR(s.y[1], std::sin(10.0), 1e-4);
}

TEST(work_is_three_evaluations_per_attempt) {
    std::size_t calls = 0;
    const Rhs counted = [&](double, const State& y, State& d) {
        ++calls;
        d[0] = -2.0 * y[0];
    };
    Solution s = integrate(counted, 0.0, {1.0}, 1.0, Options{});
    CHECK_EQ(s.evaluations, calls);
    CHECK_EQ(s.evaluations, 1 + 3 * (s.accepted + s.rejected));
}

TEST(samples_inside_the_run) {
    Options opt;
    opt.tol = {1e-8, 1e-10};
    opt.sample_times = {0.5, 1.0, 1.75};
    Solution s = integrate(decay, 0.0, {1.0}, 4.0, opt);
    CHECK_EQ(s.samples.size(), std::size_t(3));
    CHECK_NEAR(s.samples[0][0], std::exp(-0.5), 1e-6);
    CHECK_NEAR(s.samples[1][0], std::exp(-1.0), 1e-6);
    CHECK_NEAR(s.samples[2][0], std::exp(-1.75), 1e-6);
}

TEST_MAIN
