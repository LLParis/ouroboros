#include "expr.hpp"

Visitor::~Visitor() = default;

void Num::accept(Visitor& visitor) const { visitor.visit(*this); }
Ptr Num::clone() const { return std::make_unique<Num>(value); }

void Var::accept(Visitor& visitor) const { visitor.visit(*this); }
Ptr Var::clone() const { return std::make_unique<Var>(name); }

void Unary::accept(Visitor& visitor) const { visitor.visit(*this); }
Ptr Unary::clone() const { return std::make_unique<Unary>(operand->clone()); }

void Binary::accept(Visitor& visitor) const { visitor.visit(*this); }
Ptr Binary::clone() const { return std::make_unique<Binary>(op, left->clone(), right->clone()); }

bool same(const Node& a, const Node& b) {
    if (const Num* x = dynamic_cast<const Num*>(&a)) {
        const Num* y = dynamic_cast<const Num*>(&b);
        return y != nullptr && x->value == y->value;
    }
    if (const Var* x = dynamic_cast<const Var*>(&a)) {
        const Var* y = dynamic_cast<const Var*>(&b);
        return y != nullptr && x->name == y->name;
    }
    if (const Unary* x = dynamic_cast<const Unary*>(&a)) {
        const Unary* y = dynamic_cast<const Unary*>(&b);
        return y != nullptr && same(*x->operand, *y->operand);
    }
    const Binary* x = dynamic_cast<const Binary*>(&a);
    const Binary* y = dynamic_cast<const Binary*>(&b);
    if (x == nullptr || y == nullptr) return false;
    return x->op == y->op && same(*x->left, *y->left) && same(*x->right, *y->right);
}
