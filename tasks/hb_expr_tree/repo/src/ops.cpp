#include "ops.hpp"

#include <cmath>
#include <cstdio>
#include <utility>

namespace {

// ---- printing ----

// Binding strength of the node at the top of a tree: 1 for + and -, 2 for *
// and /, 3 for unary minus, 4 for ^, 5 for a single operand.
class Strength : public Visitor {
public:
    int value = 5;
    void visit(const Num& node) override { value = node.value < 0 ? 3 : 5; }
    void visit(const Var&) override { value = 5; }
    void visit(const Unary&) override { value = 3; }
    void visit(const Binary& node) override {
        value = node.op == '^' ? 4 : (node.op == '*' || node.op == '/') ? 2 : 1;
    }
};

int strength_of(const Node& node) {
    Strength strength;
    node.accept(strength);
    return strength.value;
}

class Printer : public Visitor {
public:
    std::string out;

    void visit(const Num& node) override {
        char buffer[64];
        std::snprintf(buffer, sizeof buffer, "%.10g", node.value);
        out += buffer;
    }
    void visit(const Var& node) override { out += node.name; }
    void visit(const Unary& node) override {
        out += '-';
        child(*node.operand, strength_of(*node.operand) < 3);
    }
    void visit(const Binary& node) override {
        const int own = strength_of(node);
        const int left = strength_of(*node.left);
        const int right = strength_of(*node.right);
        if (node.op == '^') {
            child(*node.left, left < 5);
            out += '^';
            child(*node.right, right < 3);
            return;
        }
        child(*node.left, left < own);
        out += ' ';
        out += node.op;
        out += ' ';
        child(*node.right, right < own);
    }

private:
    void child(const Node& node, bool parentheses) {
        if (parentheses) out += '(';
        node.accept(*this);
        if (parentheses) out += ')';
    }
};

// ---- evaluation ----

double apply(char op, double a, double b) {
    switch (op) {
        case '+':
            return a + b;
        case '-':
            return a - b;
        case '*':
            return a * b;
        case '/':
            return a / b;
        default: {
            if (a == 0 && b == 0) return 1;
            const double value = std::pow(a, b);
            if (!std::isfinite(value)) throw EvalError("the power has no finite real value");
            return value;
        }
    }
}

class Evaluator : public Visitor {
public:
    explicit Evaluator(const Env& env) : env_(env) {}
    double result = 0;

    void visit(const Num& node) override { result = node.value; }
    void visit(const Var& node) override {
        const auto found = env_.find(node.name);
        if (found == env_.end()) throw EvalError("no value for '" + node.name + "'");
        result = found->second;
    }
    void visit(Unary& node) {
        node.operand->accept(*this);
        result = -result;
    }
    void visit(const Binary& node) override {
        node.left->accept(*this);
        const double left = result;
        node.right->accept(*this);
        result = apply(node.op, left, result);
    }

private:
    const Env& env_;
};

// ---- simplification ----

bool is_number(const Node& node, double value) {
    const Num* number = dynamic_cast<const Num*>(&node);
    return number != nullptr && number->value == value;
}

Ptr simplified(const Node& node) {
    if (const Unary* unary = dynamic_cast<const Unary*>(&node)) {
        Ptr inner = simplified(*unary->operand);
        if (const Num* number = dynamic_cast<const Num*>(inner.get())) return std::make_unique<Num>(-number->value);
        if (Unary* twice = dynamic_cast<Unary*>(inner.get())) return std::move(twice->operand);
        return std::make_unique<Unary>(std::move(inner));
    }
    const Binary* binary = dynamic_cast<const Binary*>(&node);
    if (binary == nullptr) return node.clone();
    const char op = binary->op;
    Ptr left = simplified(*binary->left);
    Ptr right = simplified(*binary->right);
    const Num* a = dynamic_cast<const Num*>(left.get());
    const Num* b = dynamic_cast<const Num*>(right.get());
    if (a != nullptr && b != nullptr) {
        try {
            return std::make_unique<Num>(apply(op, a->value, b->value));
        } catch (const EvalError&) {
            return std::make_unique<Binary>(op, std::move(left), std::move(right));
        }
    }
    if ((op == '+' || op == '-') && is_number(*right, 0)) return left;
    if (op == '+' && is_number(*left, 0)) return right;
    if ((op == '*' || op == '/' || op == '^') && is_number(*right, 1)) return left;
    if (op == '*' && is_number(*left, 1)) return right;
    if (op == '*' && (is_number(*left, 0) || is_number(*right, 0))) return std::make_unique<Num>(0);
    return std::make_unique<Binary>(op, std::move(left), std::move(right));
}

}  // namespace

std::string to_text(const Node& node) {
    Printer printer;
    node.accept(printer);
    return printer.out;
}

double evaluate(const Node& node, const Env& env) {
    Evaluator evaluator(env);
    node.accept(evaluator);
    return evaluator.result;
}

Ptr simplify(const Node& node) { return simplified(node); }
