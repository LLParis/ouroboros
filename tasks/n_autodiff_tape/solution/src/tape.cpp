#include "tape.hpp"

#include <algorithm>
#include <cmath>

void Tape::evaluate(Node& n) {
    const double x = n.a == none ? 0.0 : nodes_[n.a].value;
    const double y = n.b == none ? 0.0 : nodes_[n.b].value;
    switch (n.op) {
        case Op::Input: break;
        case Op::Add: n.value = x + y; n.weight_a = 1.0; n.weight_b = 1.0; break;
        case Op::Sub: n.value = x - y; n.weight_a = 1.0; n.weight_b = -1.0; break;
        case Op::Mul: n.value = x * y; n.weight_a = y; n.weight_b = x; break;
        case Op::Div: n.value = x / y; n.weight_a = 1.0 / y; n.weight_b = -x / (y * y); break;
        case Op::Exp: n.value = std::exp(x); n.weight_a = n.value; break;
        case Op::Log: n.value = std::log(x); n.weight_a = 1.0 / x; break;
        case Op::Sin: n.value = std::sin(x); n.weight_a = std::cos(x); break;
        case Op::Softplus:
            n.value = x > 0.0 ? x + std::log1p(std::exp(-x)) : std::log1p(std::exp(x));
            n.weight_a = 1.0 / (1.0 + std::exp(-x));
            if (x < 0.0) n.weight_a = std::exp(x) / (1.0 + std::exp(x));
            break;
    }
}

Tape::Var Tape::record(Op op, Var a, Var b) {
    Node n{op, a, b, 0.0, 0.0, 0.0};
    evaluate(n);
    nodes_.push_back(n);
    return nodes_.size() - 1;
}

Tape::Var Tape::input(double value) {
    nodes_.push_back(Node{Op::Input, none, none, value, 0.0, 0.0});
    return nodes_.size() - 1;
}

Tape::Var Tape::add(Var a, Var b) { return record(Op::Add, a, b); }
Tape::Var Tape::sub(Var a, Var b) { return record(Op::Sub, a, b); }
Tape::Var Tape::mul(Var a, Var b) { return record(Op::Mul, a, b); }
Tape::Var Tape::div(Var a, Var b) { return record(Op::Div, a, b); }
Tape::Var Tape::exp(Var a) { return record(Op::Exp, a, none); }
Tape::Var Tape::log(Var a) { return record(Op::Log, a, none); }
Tape::Var Tape::sin(Var a) { return record(Op::Sin, a, none); }
Tape::Var Tape::softplus(Var a) { return record(Op::Softplus, a, none); }

void Tape::replay() {
    for (Node& n : nodes_) evaluate(n);
}

void Tape::backward(Var output) {
    adjoint_.assign(nodes_.size(), 0.0);
    adjoint_[output] = 1.0;
    for (Var i = output + 1; i-- > 0;) {
        const Node& n = nodes_[i];
        if (n.a != none) adjoint_[n.a] += adjoint_[i] * n.weight_a;
        if (n.b != none) adjoint_[n.b] += adjoint_[i] * n.weight_b;
    }
}
