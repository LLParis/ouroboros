#include "builder.hpp"

#include <utility>

Ptr num(double value) { return std::make_unique<Num>(value); }

Ptr var(const std::string& name) { return std::make_unique<Var>(name); }

Ptr neg(Ptr operand) { return std::make_unique<Unary>(std::move(operand)); }

Ptr bin(char op, Ptr left, Ptr right) { return std::make_unique<Binary>(op, std::move(left), std::move(right)); }
