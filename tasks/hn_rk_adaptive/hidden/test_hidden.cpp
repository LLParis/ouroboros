#include <limits>
#include <stdexcept>

#include "controller.hpp"
#include "integrate.hpp"
#include "mini_test.hpp"
#include "rk_step.hpp"

static const Rhs decay = [](double, const State& y, State& d) { d[0] = -y[0]; };
static const Rhs spin = [](double, const State& y, State& d) {
    d[0] = -y[1];
    d[1] = y[0];
};
// y' = y (1 - y) + cos(t): no closed form needed, only used for step checks.
static const Rhs bumpy = [](double t, const State& y, State& d) {
    d[0] = y[0] * (1.0 - y[1]) + std::cos(t);
    d[1] = -0.5 * y[1] + y[0] * t;
};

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

static Options with_tol(double rtol, double atol) {
    Options opt;
    opt.tol = {rtol, atol};
    return opt;
}

TEST(step_matches_the_tableau) {
    for (double h : {0.3, -0.2}) {
        const double t = 0.7;
        const State y{0.4, -1.1};
        State k1(2), k2(2), k3(2), k4(2), stage(2), high(2);
        bumpy(t, y, k1);
        for (int i = 0; i < 2; ++i) stage[i] = y[i] + h / 2.0 * k1[i];
        bumpy(t + h / 2.0, stage, k2);
        for (int i = 0; i < 2; ++i) stage[i] = y[i] + 3.0 * h / 4.0 * k2[i];
        bumpy(t + 3.0 * h / 4.0, stage, k3);
        for (int i = 0; i < 2; ++i) high[i] = y[i] + h * (2.0 * k1[i] + 3.0 * k2[i] + 4.0 * k3[i]) / 9.0;
        bumpy(t + h, high, k4);
        const StepResult r = bs23_step(bumpy, t, y, h, k1);
        for (int i = 0; i < 2; ++i) {
            const double low = y[i] + h * (7.0 * k1[i] + 6.0 * k2[i] + 8.0 * k3[i] + 3.0 * k4[i]) / 24.0;
            CHECK_NEAR(r.y_new[i], high[i], 1e-14);
            CHECK_NEAR(r.k_last[i], k4[i], 1e-13);
            CHECK_NEAR(r.error[i], high[i] - low, 1e-14);
        }
    }
    CHECK_EQ(throws<std::invalid_argument>([] { bs23_step(bumpy, 0.0, {1.0, 2.0}, 0.1, {1.0}); }), 1);
}

TEST(error_norm_scales_with_the_larger_state) {
    const Tolerances tol{1e-3, 0.0};
    CHECK_NEAR(error_norm({1e-3}, {1.0}, {4.0}, tol), 0.25, 1e-12);
    CHECK_NEAR(error_norm({1e-3}, {-4.0}, {1.0}, tol), 0.25, 1e-12);
    CHECK_NEAR(error_norm({2e-3, -1e-3, 0.0, 0.0}, {1.0, 1.0, 1.0, 1.0}, {1.0, 2.0, 1.0, 1.0}, tol),
               std::sqrt((4.0 + 0.25) / 4.0), 1e-12);
    CHECK_EQ(error_norm({}, {}, {}, tol), 0.0);
    CHECK_NEAR(error_norm({5e-9}, {0.0}, {0.0}, Tolerances{1e-6, 1e-9}), 5.0, 1e-9);
    int n = 0;
    n += throws<std::invalid_argument>([&] { error_norm({1.0}, {1.0, 2.0}, {1.0}, tol); });
    n += throws<std::invalid_argument>([] { error_norm({1.0}, {1.0}, {1.0}, Tolerances{0.0, 0.0}); });
    n += throws<std::invalid_argument>([] { error_norm({1.0}, {1.0}, {1.0}, Tolerances{-1e-3, 1e-6}); });
    CHECK_EQ(n, 3);
}

TEST(step_never_grows_right_after_a_rejection) {
    const StepPolicy policy;
    Decision d = decide(1e-6, true, policy);
    CHECK(d.accept);
    CHECK_NEAR(d.factor, 1.0, 1e-12);
    d = decide(0.0, true, policy);
    CHECK(d.accept);
    CHECK_NEAR(d.factor, 1.0, 1e-12);
    d = decide(1.0, true, policy);
    CHECK_NEAR(d.factor, 0.9, 1e-12);
    d = decide(27.0, true, policy);
    CHECK(!d.accept);
    CHECK_NEAR(d.factor, 0.3, 1e-12);
    d = decide(0.0, false, policy);
    CHECK(d.accept);
    CHECK_NEAR(d.factor, 5.0, 1e-12);
}

TEST(decision_limits_and_non_finite_errors) {
    const StepPolicy policy{0.8, 0.25, 3.0};
    Decision d = decide(1e9, false, policy);
    CHECK(!d.accept);
    CHECK_NEAR(d.factor, 0.25, 1e-12);
    d = decide(0.008, false, policy);
    CHECK_NEAR(d.factor, 3.0, 1e-12);
    d = decide(0.125, false, policy);
    CHECK_NEAR(d.factor, 1.6, 1e-12);
    // Loose policy: a rejected attempt still may not grow.
    d = decide(1.5, false, StepPolicy{1.5, 0.2, 5.0});
    CHECK(!d.accept);
    CHECK_NEAR(d.factor, 1.0, 1e-12);
    for (double bad : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        d = decide(bad, false, policy);
        CHECK(!d.accept);
        CHECK_EQ(d.factor, 0.25);
    }
    CHECK_EQ(throws<std::invalid_argument>([&] { decide(-0.5, false, policy); }), 1);
}

TEST(runs_backward_in_time) {
    Solution s = integrate(decay, 2.0, {1.0}, 0.0, with_tol(1e-8, 1e-12));
    CHECK_EQ(s.t, 0.0);
    CHECK_NEAR(s.y[0], std::exp(2.0), 1e-5);
    CHECK(s.accepted > 3);
    CHECK_EQ(s.evaluations, 1 + 3 * (s.accepted + s.rejected));
    Solution r = integrate(spin, 1.0, {std::cos(1.0), std::sin(1.0)}, -4.0, with_tol(1e-8, 1e-12));
    CHECK_EQ(r.t, -4.0);
    CHECK_NEAR(r.y[0], std::cos(-4.0), 1e-5);
    CHECK_NEAR(r.y[1], std::sin(-4.0), 1e-5);
}

TEST(rejections_do_not_hurt_accuracy) {
    std::size_t calls = 0;
    const Rhs counted = [&](double, const State& y, State& d) {
        ++calls;
        d[0] = -y[1];
        d[1] = y[0];
    };
    Options opt = with_tol(1e-8, 1e-12);
    opt.first_step = 6.0;
    opt.policy.max_factor = 10.0;
    opt.policy.safety = 1.0;
    Solution s = integrate(counted, 0.0, {1.0, 0.0}, 6.0, opt);
    CHECK(s.rejected >= 3);
    CHECK_EQ(s.t, 6.0);
    CHECK_NEAR(s.y[0], std::cos(6.0), 2e-5);
    CHECK_NEAR(s.y[1], std::sin(6.0), 2e-5);
    CHECK_EQ(s.evaluations, calls);
    CHECK_EQ(s.evaluations, 1 + 3 * (s.accepted + s.rejected));
}

TEST(tolerance_controls_the_error) {
    double previous = 1.0;
    for (double rtol : {1e-4, 1e-6, 1e-8}) {
        Solution s = integrate(spin, 0.0, {1.0, 0.0}, 5.0, with_tol(rtol, rtol * 1e-3));
        const double err = std::hypot(s.y[0] - std::cos(5.0), s.y[1] - std::sin(5.0));
        CHECK(err < 200.0 * rtol);
        CHECK(err < previous);
        previous = err;
    }
}

TEST(samples_at_the_ends_and_inside_the_last_step) {
    Options opt = with_tol(1e-8, 1e-12);
    opt.sample_times = {0.0, 0.0, 0.3, 2.9, 2.9, 2.999, 3.0};
    Solution s = integrate(spin, 0.0, {1.0, 0.0}, 3.0, opt);
    CHECK_EQ(s.samples.size(), std::size_t(7));
    CHECK_EQ(s.samples[0][0], 1.0);
    CHECK_EQ(s.samples[1][1], 0.0);
    CHECK_EQ(s.samples[6][0], s.y[0]);
    CHECK_EQ(s.samples[6][1], s.y[1]);
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK_NEAR(s.samples[i][0], std::cos(opt.sample_times[i]), 2e-6);
        CHECK_NEAR(s.samples[i][1], std::sin(opt.sample_times[i]), 2e-6);
    }
    Solution plain = integrate(spin, 0.0, {1.0, 0.0}, 3.0, with_tol(1e-8, 1e-12));
    CHECK_EQ(plain.accepted, s.accepted);
    CHECK_EQ(plain.y[0], s.y[0]);
    CHECK(plain.samples.empty());
    // One shortened step: the first attempt would reach 0.5 but must stop at 0.3.
    Options one = with_tol(1e-2, 1e-4);
    one.first_step = 0.5;
    one.sample_times = {0.15};
    Solution o = integrate(spin, 0.0, {1.0, 0.0}, 0.3, one);
    CHECK_EQ(o.accepted, std::size_t(1));
    CHECK_EQ(o.rejected, std::size_t(0));
    CHECK_NEAR(o.samples[0][0], std::cos(0.15), 1e-3);
    CHECK_NEAR(o.samples[0][1], std::sin(0.15), 1e-3);
}

TEST(samples_on_a_backward_run) {
    Options opt = with_tol(1e-8, 1e-12);
    opt.sample_times = {2.0, 1.5, 0.25, 0.001, 0.0};
    Solution s = integrate(decay, 2.0, {std::exp(-2.0)}, 0.0, opt);
    CHECK_EQ(s.samples.size(), std::size_t(5));
    CHECK_EQ(s.samples[0][0], std::exp(-2.0));
    CHECK_EQ(s.samples[4][0], s.y[0]);
    for (std::size_t i = 0; i < 5; ++i) CHECK_NEAR(s.samples[i][0], std::exp(-opt.sample_times[i]), 2e-6);
}

TEST(awkward_end_times_are_hit_exactly) {
    for (double t_end : {0.1 * 3.0, 1.0 / 3.0, 7.123456789, 1e-9}) {
        Solution s = integrate(decay, 0.0, {1.0}, t_end, with_tol(1e-7, 1e-12));
        CHECK_EQ(s.t, t_end);
        CHECK_NEAR(s.y[0], std::exp(-t_end), 1e-5);
    }
    std::size_t calls = 0;
    const Rhs counted = [&](double, const State& y, State& d) {
        ++calls;
        d[0] = y[0];
    };
    Options opt;
    opt.sample_times = {1.5, 1.5};
    Solution same = integrate(counted, 1.5, {2.0}, 1.5, opt);
    CHECK_EQ(same.t, 1.5);
    CHECK_EQ(same.y[0], 2.0);
    CHECK_EQ(same.accepted + same.rejected + same.evaluations + calls, std::size_t(0));
    CHECK_EQ(same.samples.size(), std::size_t(2));
    CHECK_EQ(same.samples[1][0], 2.0);
}

TEST(cubic_solutions_are_reproduced_exactly) {
    const Rhs square = [](double t, const State&, State& d) { d[0] = 3.0 * t * t - 2.0 * t; };
    Options opt = with_tol(1e-6, 1e-9);
    opt.sample_times = {0.4, 1.1};
    Solution s = integrate(square, -1.0, {-2.0}, 2.0, opt);
    CHECK_NEAR(s.y[0], 8.0 - 4.0, 1e-11);
    CHECK_NEAR(s.samples[0][0], 0.064 - 0.16, 1e-11);
    CHECK_NEAR(s.samples[1][0], 1.331 - 1.21, 1e-11);
}

TEST(a_singularity_ends_in_a_runtime_error) {
    const Rhs blow = [](double, const State& y, State& d) { d[0] = y[0] * y[0]; };
    Options opt = with_tol(1e-6, 1e-9);
    opt.max_attempts = 3000;
    CHECK_EQ(throws<std::runtime_error>([&] { integrate(blow, 0.0, {1.0}, 2.0, opt); }), 1);
    opt.max_attempts = 5;
    CHECK_EQ(throws<std::runtime_error>([&] { integrate(spin, 0.0, {1.0, 0.0}, 100.0, opt); }), 1);
    Solution near = integrate(blow, 0.0, {1.0}, 0.9, with_tol(1e-8, 1e-12));
    CHECK_NEAR(near.y[0], 10.0, 1e-4);
}

TEST(rejects_bad_options) {
    int n = 0;
    Options opt;
    opt.first_step = -0.1;
    n += throws<std::invalid_argument>([&] { integrate(decay, 0.0, {1.0}, 1.0, opt); });
    opt = Options{};
    opt.max_attempts = 0;
    n += throws<std::invalid_argument>([&] { integrate(decay, 0.0, {1.0}, 1.0, opt); });
    opt = Options{};
    opt.sample_times = {0.5, 0.25};
    n += throws<std::invalid_argument>([&] { integrate(decay, 0.0, {1.0}, 1.0, opt); });
    opt.sample_times = {0.5, 1.5};
    n += throws<std::invalid_argument>([&] { integrate(decay, 0.0, {1.0}, 1.0, opt); });
    opt.sample_times = {0.25, 0.5};
    n += throws<std::invalid_argument>([&] { integrate(decay, 1.0, {1.0}, 0.0, opt); });
    opt.sample_times = {-0.1};
    n += throws<std::invalid_argument>([&] { integrate(decay, 0.0, {1.0}, 1.0, opt); });
    opt = with_tol(0.0, 0.0);
    n += throws<std::invalid_argument>([&] { integrate(decay, 0.0, {1.0}, 1.0, opt); });
    CHECK_EQ(n, 7);
}

TEST_MAIN
