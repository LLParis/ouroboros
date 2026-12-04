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

std::vector<double> residual(const CsrMatrix& A, const std::vector<double>& b, const std::vector<double>& x) {
    std::vector<double> r = csr_matvec(A, x);
    for (std::size_t i = 0; i < r.size(); ++i) r[i] = b[i] - r[i];
    return r;
}

}  // namespace

CgResult pcg(const CsrMatrix& A, const std::vector<double>& b, const CgOptions& options) {
    const std::size_t n = A.rows;
    if (A.cols != n) throw std::invalid_argument("pcg: matrix is not square");
    if (b.size() != n) throw std::invalid_argument("pcg: right-hand side has the wrong size");
    if (!options.x0.empty() && options.x0.size() != n) throw std::invalid_argument("pcg: x0 has the wrong size");

    CgResult res;
    if (n == 0) {
        res.converged = true;
        return res;
    }

    std::vector<double> inv_diag(n, 1.0);
    if (options.jacobi) {
        const std::vector<double> d = csr_diagonal(A);
        for (std::size_t i = 0; i < n; ++i) {
            if (!(d[i] > 0.0)) throw std::domain_error("pcg: diagonal entry is not positive");
            inv_diag[i] = 1.0 / d[i];
        }
    }

    const double bnorm = std::sqrt(dot(b, b));
    if (bnorm == 0.0) {
        res.x.assign(n, 0.0);
        res.converged = true;
        return res;
    }
    res.x = options.x0.empty() ? std::vector<double>(n, 0.0) : options.x0;
    const double tol = std::max(options.rtol * bnorm, options.atol);

    std::vector<double> r = residual(A, b, res.x);
    double rnorm = std::sqrt(dot(r, r));
    std::vector<double> z(n), p(n);
    auto restart = [&](double& rz) {
        for (std::size_t i = 0; i < n; ++i) z[i] = inv_diag[i] * r[i];
        p = z;
        rz = dot(r, z);
    };
    double rz = 0.0;
    restart(rz);

    for (;;) {
        if (rnorm <= tol) {
            // Confirm with the residual of the actual iterate.
            r = residual(A, b, res.x);
            rnorm = std::sqrt(dot(r, r));
            if (rnorm <= tol) {
                res.converged = true;
                break;
            }
            restart(rz);
        }
        if (res.iterations >= options.max_iter) break;
        const std::vector<double> Ap = csr_matvec(A, p);
        const double pAp = dot(p, Ap);
        if (!(pAp > 0.0)) throw std::domain_error("pcg: matrix is not positive definite");
        const double alpha = rz / pAp;
        for (std::size_t i = 0; i < n; ++i) {
            res.x[i] += alpha * p[i];
            r[i] -= alpha * Ap[i];
        }
        for (std::size_t i = 0; i < n; ++i) z[i] = inv_diag[i] * r[i];
        const double rz_next = dot(r, z);
        const double beta = rz_next / rz;
        rz = rz_next;
        for (std::size_t i = 0; i < n; ++i) p[i] = z[i] + beta * p[i];
        rnorm = std::sqrt(dot(r, r));
        ++res.iterations;
    }
    const std::vector<double> rt = residual(A, b, res.x);
    res.residual_norm = std::sqrt(dot(rt, rt));
    res.converged = res.residual_norm <= tol;
    return res;
}
