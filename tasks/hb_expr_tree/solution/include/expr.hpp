#pragma once
#include <memory>
#include <string>

struct Num;
struct Var;
struct Unary;
struct Binary;

// Something that walks a tree. A visitor overrides visit for the kinds of
// node it cares about; the other kinds are passed over.
class Visitor {
public:
    virtual ~Visitor();
    virtual void visit(const Num&) {}
    virtual void visit(const Var&) {}
    virtual void visit(const Unary&) {}
    virtual void visit(const Binary&) {}
};

class Node {
public:
    virtual ~Node() = default;

    // Calls the visit function of the visitor that belongs to this node's kind.
    virtual void accept(Visitor& visitor) const = 0;

    // A deep copy. The copy shares no node with the original.
    virtual std::unique_ptr<Node> clone() const = 0;
};

using Ptr = std::unique_ptr<Node>;

struct Num : Node {
    double value;
    explicit Num(double v) : value(v) {}
    void accept(Visitor& visitor) const override;
    Ptr clone() const override;
};

struct Var : Node {
    std::string name;
    explicit Var(std::string n) : name(std::move(n)) {}
    void accept(Visitor& visitor) const override;
    Ptr clone() const override;
};

// Unary minus.
struct Unary : Node {
    Ptr operand;
    explicit Unary(Ptr o) : operand(std::move(o)) {}
    void accept(Visitor& visitor) const override;
    Ptr clone() const override;
};

// op is one of + - * / ^
struct Binary : Node {
    char op;
    Ptr left;
    Ptr right;
    Binary(char o, Ptr l, Ptr r) : op(o), left(std::move(l)), right(std::move(r)) {}
    void accept(Visitor& visitor) const override;
    Ptr clone() const override;
};

// True when the two trees have the same shape and the same operators, names
// and numbers in the same places.
bool same(const Node& a, const Node& b);
