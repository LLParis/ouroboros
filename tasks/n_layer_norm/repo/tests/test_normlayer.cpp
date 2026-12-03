#include "mini_test.hpp"
#include "normlayer.hpp"

TEST(layer_forward_without_eps) {
    const Vec x{1.0, 2.0, 3.0, 4.0};
    const double s = std::sqrt(1.25);
    Vec y = layer_norm(x, {1.0, 1.0, 1.0, 1.0}, {0.0, 0.0, 0.0, 0.0}, 0.0);
    for (std::size_t i = 0; i < 4; ++i) CHECK_NEAR(y[i], (x[i] - 2.5) / s, 1e-12);
    Vec z = layer_norm(x, {2.0, 2.0, 2.0, 2.0}, {1.0, 1.0, 1.0, 1.0}, 0.0);
    for (std::size_t i = 0; i < 4; ++i) CHECK_NEAR(z[i], 2.0 * (x[i] - 2.5) / s + 1.0, 1e-12);
}

TEST(layer_forward_with_eps) {
    const Vec x{1.0, 2.0, 3.0, 4.0};
    Vec y = layer_norm(x, {1.0, 1.0, 1.0, 1.0}, {0.0, 0.0, 0.0, 0.0}, 0.75);
    for (std::size_t i = 0; i < 4; ++i) CHECK_NEAR(y[i], (x[i] - 2.5) / std::sqrt(2.0), 1e-12);
}

TEST(rms_forward_without_eps) {
    Vec y = rms_norm({3.0, 4.0}, {2.0, 0.5}, 0.0);
    CHECK_NEAR(y[0], 6.0 / std::sqrt(12.5), 1e-12);
    CHECK_NEAR(y[1], 2.0 / std::sqrt(12.5), 1e-12);
}

TEST(layer_backward_gain_and_bias) {
    const Vec x{1.0, 2.0, 3.0, 4.0}, dy{1.0, -1.0, 2.0, 0.5};
    NormGrads g = layer_norm_backward(x, {1.0, 1.0, 1.0, 1.0}, 0.0, dy);
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK_NEAR(g.dbias[i], dy[i], 1e-12);
        CHECK_NEAR(g.dgain[i], dy[i] * (x[i] - 2.5) / std::sqrt(1.25), 1e-12);
    }
}

TEST(layer_backward_dx_shared_gain) {
    NormGrads g = layer_norm_backward({1.0, 2.0, 4.0, 7.0}, {1.5, 1.5, 1.5, 1.5}, 0.1, {0.3, -0.2, 0.5, 0.1});
    CHECK_NEAR(g.dx[0], 0.0924273356467084, 1e-10);
    CHECK_NEAR(g.dx[1], -0.236371546899779, 1e-10);
    CHECK_NEAR(g.dx[2], 0.208491825983395, 1e-10);
    CHECK_NEAR(g.dx[3], -0.0645476147303242, 1e-10);
}

TEST(rms_backward_without_eps) {
    NormGrads g = rms_norm_backward({3.0, -4.0}, {2.0, 0.5}, 0.0, {1.0, -1.0});
    CHECK_NEAR(g.dx[0], 0.294156420973604, 1e-10);
    CHECK_NEAR(g.dx[1], 0.220617315730203, 1e-10);
    CHECK_NEAR(g.dgain[0], 3.0 / std::sqrt(12.5), 1e-12);
    CHECK_NEAR(g.dgain[1], 4.0 / std::sqrt(12.5), 1e-12);
    CHECK(g.dbias.empty());
}

TEST_MAIN
