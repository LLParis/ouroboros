#pragma once
#include <cstddef>
#include <vector>

// Conventions shared by the whole solver
// --------------------------------------
// * The problem is -u'' = f on (0, 1) with u(0) = u(1) = 0.
// * A grid has n interior points x_i = (i + 1) * h, i = 0 .. n - 1, with
//   h = 1 / (n + 1). The two boundary points are not stored; their value is
//   0 wherever a formula reaches for them.
// * Only sizes n = 2^k - 1 (1, 3, 7, 15, ...) are grids. The next coarser
//   grid of a grid with n >= 3 points has (n - 1) / 2 points, and coarse
//   point i lies exactly on fine point 2 * i + 1.
// * The discrete operator is (A u)_i = (2 u_i - u_(i-1) - u_(i+1)) / h^2.
// * Invalid sizes and arguments throw std::invalid_argument.
using Vec = std::vector<double>;

// True if n is a grid size.
bool is_grid_size(std::size_t n);

// A u for a grid vector u.
Vec apply_poisson(const Vec& u);

// The residual f - A u.
Vec residual(const Vec& u, const Vec& f);

// `sweeps` sweeps of damped Jacobi. One sweep replaces u by
//   u + omega * D^-1 (f - A u),   D = the diagonal of A,
// where every component of the right side uses the OLD u: the sweep is
// simultaneous, not one point after the other.
void jacobi(Vec& u, const Vec& f, double omega, std::size_t sweeps);

// Largest absolute entry; 0 for an empty vector.
double max_norm(const Vec& v);
