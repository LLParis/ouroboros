#pragma once
#include <string>

#include "expr.hpp"

// Short ways to build trees by hand.
Ptr num(double value);
Ptr var(const std::string& name);
Ptr neg(Ptr operand);
Ptr bin(char op, Ptr left, Ptr right);
