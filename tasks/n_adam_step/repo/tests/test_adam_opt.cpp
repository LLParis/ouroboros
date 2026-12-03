#include "adam_opt.hpp"
#include "mini_test.hpp"

TEST(first_step_moves_by_the_learning_rate) {
    AdamConfig c;
    c.lr = 0.1;
    AdamOptimizer opt(2, c);
    std::vector<double> theta{1.0, -2.0};
    opt.step(theta, {0.5, -3.0});
    CHECK_NEAR(theta[0], 1.0 - 0.1 * 0.5 / (0.5 + 1e-8), 1e-12);
    CHECK_NEAR(theta[1], -2.0 + 0.1 * 3.0 / (3.0 + 1e-8), 1e-12);
}

TEST(moments_after_two_steps) {
    AdamOptimizer opt(2, AdamConfig{});
    std::vector<double> theta{0.0, 0.0};
    opt.step(theta, {1.0, -2.0});
    opt.step(theta, {3.0, 0.5});
    CHECK_EQ(opt.steps(), std::size_t(2));
    CHECK_NEAR(opt.first_moment()[0], 0.39, 1e-12);
    CHECK_NEAR(opt.first_moment()[1], -0.13, 1e-12);
    CHECK_NEAR(opt.second_moment()[0], 0.009999, 1e-12);
    CHECK_NEAR(opt.second_moment()[1], 0.004246, 1e-12);
}

TEST(zero_gradient_leaves_parameters) {
    AdamOptimizer opt(2, AdamConfig{});
    std::vector<double> theta{3.0, -4.0};
    opt.step(theta, {0.0, 0.0});
    CHECK_EQ(theta[0], 3.0);
    CHECK_EQ(theta[1], -4.0);
    CHECK_EQ(opt.steps(), std::size_t(1));
}

TEST(clipping_limits_the_gradient) {
    AdamConfig c;
    c.clip_norm = 5.0;
    AdamOptimizer opt(2, c);
    std::vector<double> theta{0.0, 0.0};
    opt.step(theta, {30.0, 40.0});
    CHECK_NEAR(opt.last_grad_norm(), 50.0, 1e-12);
    CHECK_NEAR(opt.first_moment()[0], 0.3, 1e-12);
    CHECK_NEAR(opt.first_moment()[1], 0.4, 1e-12);
    opt.step(theta, {3.0, 0.0});
    CHECK_NEAR(opt.last_grad_norm(), 3.0, 1e-12);
    CHECK_NEAR(opt.first_moment()[0], 0.57, 1e-12);
    CHECK_NEAR(opt.first_moment()[1], 0.36, 1e-12);
}

TEST(coupled_decay_enters_the_moments) {
    AdamConfig c;
    c.weight_decay = 0.1;
    AdamOptimizer opt(1, c);
    std::vector<double> theta{2.0};
    opt.step(theta, {0.0});
    CHECK_NEAR(opt.first_moment()[0], 0.02, 1e-12);
    CHECK_NEAR(opt.second_moment()[0], 4e-5, 1e-14);
    CHECK(theta[0] < 2.0);
}

TEST(decoupled_decay_with_zero_gradient) {
    AdamConfig c;
    c.lr = 0.1;
    c.weight_decay = 0.5;
    c.decoupled = true;
    AdamOptimizer opt(2, c);
    std::vector<double> theta{2.0, -4.0};
    opt.step(theta, {0.0, 0.0});
    CHECK_NEAR(theta[0], 1.9, 1e-12);
    CHECK_NEAR(theta[1], -3.8, 1e-12);
    CHECK_EQ(opt.first_moment()[0], 0.0);
    CHECK_EQ(opt.second_moment()[1], 0.0);
}

TEST_MAIN
