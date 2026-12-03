#include "mini_test.hpp"
#include "tape.hpp"

TEST(product_and_sum) {
    Tape t;
    auto x = t.input(3.0), y = t.input(4.0);
    auto z = t.add(t.mul(x, y), t.sin(x));
    t.backward(z);
    CHECK_NEAR(t.grad(x), 4.0 + std::cos(3.0), 1e-12);
    CHECK_NEAR(t.grad(y), 3.0, 1e-12);
}

TEST(variable_used_twice) {
    Tape t;
    auto x = t.input(5.0);
    t.backward(t.mul(x, x));
    CHECK_NEAR(t.grad(x), 10.0, 1e-12);
}

TEST(reciprocal) {
    Tape t;
    auto one = t.input(1.0), x = t.input(4.0);
    t.backward(t.div(one, x));
    CHECK_NEAR(t.grad(x), -1.0 / 16.0, 1e-12);
}

TEST(quotient_of_two_inputs) {
    Tape t;
    auto a = t.input(3.0), b = t.input(2.0);
    t.backward(t.div(a, b));
    CHECK_NEAR(t.grad(a), 0.5, 1e-12);
    CHECK_NEAR(t.grad(b), -0.75, 1e-12);
}

TEST(shared_node_both_operand_orders) {
    Tape t;
    auto x = t.input(2.0);
    auto y = t.mul(x, x);
    auto z = t.mul(y, y);
    t.backward(t.add(y, z));
    CHECK_NEAR(t.grad(x), 4.0 + 32.0, 1e-12);
    t.backward(t.add(z, y));
    CHECK_NEAR(t.grad(x), 4.0 + 32.0, 1e-12);
}

TEST(gradient_after_replay) {
    Tape t;
    auto x = t.input(1.0), y = t.input(2.0);
    auto z = t.mul(t.exp(x), y);
    t.set(x, 0.5);
    t.set(y, 3.0);
    t.replay();
    t.backward(z);
    CHECK_NEAR(t.value(z), 3.0 * std::exp(0.5), 1e-12);
    CHECK_NEAR(t.grad(x), 3.0 * std::exp(0.5), 1e-12);
    CHECK_NEAR(t.grad(y), std::exp(0.5), 1e-12);
}

TEST_MAIN
