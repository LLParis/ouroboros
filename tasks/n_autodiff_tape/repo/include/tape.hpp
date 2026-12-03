#pragma once
#include <cstddef>
#include <vector>

// Reverse-mode automatic differentiation over a recorded tape. Each operation
// appends a node and returns its id. Expressions may share nodes freely.
class Tape {
public:
    using Var = std::size_t;

    Var input(double value);
    Var add(Var a, Var b);
    Var sub(Var a, Var b);
    Var mul(Var a, Var b);
    Var div(Var a, Var b);
    Var exp(Var a);
    Var log(Var a);
    Var sin(Var a);

    // log(1 + e^a). The value and its derivative stay finite and accurate for
    // every finite a, including very large and very negative ones.
    Var softplus(Var a);

    double value(Var v) const { return nodes_[v].value; }

    // Changes an input's value. Nothing else changes until replay().
    void set(Var input, double value) { nodes_[input].value = value; }

    // Recomputes every node from the current input values, in recorded order.
    // backward() afterwards differentiates at the new point.
    void replay();

    // Computes d output / d v for every node v. May be called any number of
    // times, for any node as output; each call replaces the previous results.
    // Nodes that output does not depend on get 0.
    void backward(Var output);

    double grad(Var v) const { return adjoint_[v]; }

private:
    enum class Op { Input, Add, Sub, Mul, Div, Exp, Log, Sin, Softplus };
    static constexpr Var none = static_cast<Var>(-1);
    struct Node {
        Op op;
        Var a, b;
        double value;
        double weight_a, weight_b;
    };
    Var record(Op op, Var a, Var b);
    void evaluate(Node& node);
    std::vector<Node> nodes_;
    std::vector<double> adjoint_;
};
