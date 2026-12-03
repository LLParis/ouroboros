#include <random>

#include "mini_test.hpp"
#include "tape.hpp"

// A seeded random expression DAG over three inputs. Every node stays well inside
// each operation's domain because log and div only ever see softplus(...) + 1.
struct Graph {
    Tape t;
    std::vector<Tape::Var> inputs, nodes;
    Tape::Var output = 0;
};

static void build(Graph& g, unsigned seed, int count) {
    std::mt19937 gen(seed);
    std::uniform_int_distribution<int> op(0, 7);
    g.inputs = {g.t.input(0.3), g.t.input(-0.7), g.t.input(1.1)};
    g.nodes = g.inputs;
    for (int i = 0; i < count; ++i) {
        auto a = g.nodes[gen() % g.nodes.size()], b = g.nodes[gen() % g.nodes.size()];
        Tape::Var v = 0;
        switch (op(gen)) {
            case 0: v = g.t.add(a, b); break;
            case 1: v = g.t.sub(a, b); break;
            case 2: v = g.t.mul(g.t.sin(a), g.t.sin(b)); break;
            case 3: v = g.t.div(g.t.sin(a), g.t.add(g.t.softplus(b), g.t.input(1.0))); break;
            case 4: v = g.t.sin(a); break;
            case 5: v = g.t.softplus(g.t.sin(a)); break;
            case 6: v = g.t.log(g.t.add(g.t.softplus(a), g.t.input(1.0))); break;
            case 7: v = g.t.exp(g.t.sin(a)); break;
        }
        g.nodes.push_back(v);
    }
    g.output = g.nodes.back();
    for (std::size_t k = g.nodes.size() - 6; k + 1 < g.nodes.size(); ++k) g.output = g.t.add(g.nodes[k], g.output);
}

static void check_against_differences(Graph& g, std::vector<double> at) {
    for (std::size_t i = 0; i < 3; ++i) g.t.set(g.inputs[i], at[i]);
    g.t.replay();
    g.t.backward(g.output);
    std::vector<double> grad;
    for (auto v : g.inputs) grad.push_back(g.t.grad(v));
    const double h = 1e-5;
    for (std::size_t i = 0; i < 3; ++i) {
        std::vector<double> p = at;
        p[i] += h;
        for (std::size_t k = 0; k < 3; ++k) g.t.set(g.inputs[k], p[k]);
        g.t.replay();
        double up = g.t.value(g.output);
        p[i] -= 2.0 * h;
        for (std::size_t k = 0; k < 3; ++k) g.t.set(g.inputs[k], p[k]);
        g.t.replay();
        double down = g.t.value(g.output);
        CHECK_NEAR(grad[i], (up - down) / (2.0 * h), 1e-5 * (1.0 + std::fabs(grad[i])));
    }
}

TEST(random_graphs_match_differences) {
    for (unsigned seed = 1; seed <= 40; ++seed) {
        Graph g;
        build(g, seed, 30);
        check_against_differences(g, {0.3, -0.7, 1.1});
    }
}

TEST(random_graphs_after_moving_inputs) {
    for (unsigned seed = 41; seed <= 80; ++seed) {
        Graph g;
        build(g, seed, 30);
        g.t.backward(g.output);
        check_against_differences(g, {-1.3, 0.4, 0.9});
    }
}

TEST(backward_is_repeatable_and_selects_output) {
    Tape t;
    auto x = t.input(2.0), y = t.input(3.0);
    auto p = t.mul(x, y), q = t.add(x, y);
    t.backward(p);
    t.backward(p);
    CHECK_NEAR(t.grad(x), 3.0, 1e-12);
    t.backward(q);
    CHECK_NEAR(t.grad(x), 1.0, 1e-12);
    CHECK_NEAR(t.grad(p), 0.0, 1e-12);
}

TEST(intermediate_output_ignores_later_nodes) {
    Tape t;
    auto x = t.input(2.0);
    auto y = t.mul(x, x);
    t.mul(y, y);
    t.backward(y);
    CHECK_NEAR(t.grad(x), 4.0, 1e-12);
    CHECK_NEAR(t.grad(y), 1.0, 1e-12);
}

TEST(deep_shared_chain) {
    Tape t;
    auto x = t.input(1.5);
    auto v = x;
    double expect = 1.0;
    for (int i = 0; i < 25; ++i) {
        v = t.add(v, v);
        expect *= 2.0;
    }
    t.backward(v);
    CHECK_NEAR(t.grad(x), expect, 1e-3);
}

TEST(softplus_huge_arguments) {
    Tape t;
    auto x = t.input(1000.0);
    auto s = t.softplus(x);
    t.backward(s);
    CHECK_NEAR(t.value(s), 1000.0, 1e-9);
    CHECK_NEAR(t.grad(x), 1.0, 1e-12);
    t.set(x, -1000.0);
    t.replay();
    t.backward(s);
    CHECK(std::isfinite(t.value(s)));
    CHECK_NEAR(t.value(s), 0.0, 1e-300);
    CHECK_NEAR(t.grad(x), 0.0, 1e-300);
}

TEST(softplus_accuracy_for_moderate_arguments) {
    Tape t;
    auto x = t.input(-40.0);
    auto s = t.softplus(x);
    t.backward(s);
    const double e = std::exp(-40.0);
    CHECK_NEAR(t.value(s) / e, 1.0, 1e-9);
    CHECK_NEAR(t.grad(x) / e, 1.0, 1e-9);
    t.set(x, 40.0);
    t.replay();
    t.backward(s);
    CHECK_NEAR(t.value(s), 40.0, 1e-9);
    CHECK_NEAR(t.grad(x), 1.0, 1e-12);
}

TEST_MAIN
