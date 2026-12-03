#pragma once
#include <functional>
#include <vector>

using Op = std::function<std::vector<double>(const std::vector<double>&)>;

struct CgResult {
    int iterations;
    bool converged;
};

// Preconditioned conjugate gradient. A is symmetric positive definite, and M
// applies a symmetric positive definite approximation of the inverse of A.
//
// x holds the initial guess on entry and the answer on return. Iteration stops
// once the 2-norm of b - A x is at most tol times the 2-norm of b. If the initial
// guess already meets that test, x is left alone and iterations is 0. If b is all
// zero, x becomes all zero and iterations is 0. iterations counts the search
// directions used. converged is false if max_iter directions were not enough.
// Throws std::invalid_argument if x and b differ in length.
CgResult pcg(const Op& A, const Op& M, const std::vector<double>& b, std::vector<double>& x, double tol,
             int max_iter);
