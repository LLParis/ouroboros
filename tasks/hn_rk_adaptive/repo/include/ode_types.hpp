#pragma once
#include <functional>
#include <vector>

// Conventions shared by the whole solver
// --------------------------------------
// * The problem is y'(t) = f(t, y) for a state vector y.
// * A step size h carries the direction of integration: it is positive when
//   time runs forward and negative when it runs backward. Every formula
//   below holds for both signs.
// * "Attempt" means one trial step, accepted or rejected.
// * Invalid arguments throw std::invalid_argument.
using State = std::vector<double>;

// Writes f(t, y) into dydt, which already has the size of y.
using Rhs = std::function<void(double t, const State& y, State& dydt)>;
