#include "cg.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

double dot(const std::vector<double>& a, const std::vector<double>& b) {
    double s = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
    return s;
}

}  // namespace

CgResult pcg(const CsrMatrix& A, const std::vector<double>& b, const CgOptions& options) {
    const std::size_t n = A.rows;
    if (A.cols != n) throw std::invalid_argument("pcg: matrix is not square");
    if (b.size() != n) throw std::invalid_argument("pcg: right-hand side has the wrong size");
    if (!options.x0.empty() && options.x0.size() != n) throw std::invalid_argument("pcg: x0 has the wrong size");

    CgResult res;
    res.x = options.x0.empty() ? std::vector<double>(n, 0.0) : options.x0;

    std::vector<double> precond(n, 1.0);
    if (options.jacobi) {
        const std::vector<double> d = csr_diagonal(A);
        for (std::size_t i = 0; i < n; ++i) precond[i] = d[i];
    }

    std::vector<double> r = csr_matvec(A, res.x);
    for (std::size_t i = 0; i < n; ++i) r[i] = b[i] - r[i];
    double rnorm = std::sqrt(dot(r, r));
    const double tol = std::max(options.rtol * rnorm, options.atol);

    std::vector<double> z(n), p(n);
    for (std::size_t i = 0; i < n; ++i) z[i] = precond[i] * r[i];
    p = z;
    double rz = dot(r, z);

    while (res.iterations < options.max_iter) {
        if (rnorm <= tol) {
            res.converged = true;
            break;
        }
        const std::vector<double> Ap = csr_matvec(A, p);
        const double alpha = rz / dot(p, Ap);
        for (std::size_t i = 0; i < n; ++i) {
            res.x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        for (std::size_t i = 0; i < n; ++i) z[i] = precond[i] * r[i];
        const double rz_next = dot(r, z);
        const double beta = rz_next / rz;
        rz = rz_next;
        for (std::size_t i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
        rnorm = std::sqrt(rz);
        ++res.iterations;
    }
    res.residual_norm = rnorm;
    return res;
}

