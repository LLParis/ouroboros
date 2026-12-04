#include "newton.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

bool solve_linear(std::vector<double> A, std::vector<double> b, std::size_t n, std::vector<double>& x) {
    if (n == 0 || A.size() != n * n || b.size() != n) throw std::invalid_argument("solve_linear: sizes");
    for (std::size_t k = 0; k < n; ++k) {
        // Bring the largest remaining entry of column k to the diagonal.
        std::size_t pivot = k;
        for (std::size_t r = k + 1; r < n; ++r) {
            if (std::fabs(A[r * n + k]) > std::fabs(A[pivot * n + k])) pivot = r;
        }
        if (A[pivot * n + k] == 0.0) return false;
        if (pivot != k) {
            for (std::size_t c = 0; c < n; ++c) std::swap(A[k * n + c], A[pivot * n + c]);
            std::swap(b[k], b[pivot]);
        }
        for (std::size_t r = k + 1; r < n; ++r) {
            const double factor = A[r * n + k] / A[k * n + k];
            if (factor == 0.0) continue;
            for (std::size_t c = k; c < n; ++c) A[r * n + c] -= factor * A[k * n + c];
            b[r] -= factor * b[k];
        }
    }
    std::vector<double> solution(n);
    for (std::size_t k = n; k-- > 0;) {
        double sum = b[k];
        for (std::size_t c = k + 1; c < n; ++c) sum -= A[k * n + c] * solution[c];
        solution[k] = sum / A[k * n + k];
    }
    x = std::move(solution);
    return true;
}

namespace {

double max_abs(const std::vector<double>& v) {
    double m = 0.0;
    for (double e : v) m = std::fabs(e) > m ? std::fabs(e) : m;
    return m;
}

double norm2(const std::vector<double>& v) {
    double s = 0.0;
    for (double e : v) s += e * e;
    return std::sqrt(s);
}

Jacobian square_jacobian(const DualFn& F, const std::vector<double>& x) {
    Jacobian jac = jacobian(F, x);
    if (jac.m != jac.n) throw std::invalid_argument("newton_solve: F must return as many values as it takes");
    return jac;
}

}  // namespace

NewtonResult newton_solve(const DualFn& F, const std::vector<double>& x0, NewtonOptions options) {
    if (x0.empty()) throw std::invalid_argument("newton_solve: empty start");
    const std::size_t n = x0.size();
    NewtonResult result;
    result.x = x0;
    Jacobian jac = square_jacobian(F, result.x);
    for (;;) {
        result.residual = max_abs(jac.f);
        if (result.residual <= options.tol) {
            result.status = NewtonStatus::Converged;
            return result;
        }
        if (result.iterations >= options.max_iter) {
            result.status = NewtonStatus::MaxIterations;
            return result;
        }
        std::vector<double> rhs(n), d;
        for (std::size_t i = 0; i < n; ++i) rhs[i] = -jac.f[i];
        if (!solve_linear(jac.J, rhs, n, d)) {
            result.status = NewtonStatus::Singular;
            return result;
        }
        const double base = norm2(jac.f);
        double t = 1.0;
        std::size_t halved = 0;
        bool accepted = false;
        for (;;) {
            std::vector<double> trial(n);
            for (std::size_t i = 0; i < n; ++i) trial[i] = result.x[i] + t * d[i];
            Jacobian next = square_jacobian(F, trial);
            if (norm2(next.f) < base) {
                result.x = std::move(trial);
                jac = std::move(next);
                accepted = true;
                break;
            }
            if (halved == options.max_halvings) break;
            t *= 0.5;
            ++halved;
            ++result.halvings;
        }
        if (!accepted) {
            result.status = NewtonStatus::LineSearchFailed;
            return result;
        }
        ++result.iterations;
    }
}
