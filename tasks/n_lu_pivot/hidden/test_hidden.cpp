#include <random>
#include <stdexcept>

#include "lu.hpp"
#include "mini_test.hpp"

static Matrix random_matrix(std::size_t n, double scale, unsigned seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-scale, scale);
    Matrix a(n);
    for (double& v : a.a) v = value(gen);
    return a;
}

static double relative_residual(const Matrix& a, const std::vector<double>& x, const std::vector<double>& b) {
    double worst = 0.0, top = 0.0;
    for (double v : b) top = std::fmax(top, std::fabs(v));
    for (std::size_t i = 0; i < a.n; ++i) {
        double sum = -b[i];
        for (std::size_t j = 0; j < a.n; ++j) sum += a(i, j) * x[j];
        worst = std::fmax(worst, std::fabs(sum));
    }
    return worst / top;
}

static double cofactor_det(const Matrix& a) {
    if (a.n == 1) return a(0, 0);
    double det = 0.0;
    for (std::size_t c = 0; c < a.n; ++c) {
        Matrix sub(a.n - 1);
        for (std::size_t r = 1; r < a.n; ++r) {
            for (std::size_t k = 0, w = 0; k < a.n; ++k) {
                if (k != c) sub(r - 1, w++) = a(r, k);
            }
        }
        det += (c % 2 ? -1.0 : 1.0) * a(0, c) * cofactor_det(sub);
    }
    return det;
}

TEST(pa_equals_lu_random) {
    for (std::size_t n = 2; n <= 12; ++n) {
        Matrix a = random_matrix(n, 1.0, unsigned(100 + n));
        Lu f(a);
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                double sum = 0.0;
                for (std::size_t k = 0; k < n; ++k) sum += f.l(i, k) * f.u(k, j);
                CHECK_NEAR(sum, a(f.perm()[i], j), 1e-11);
            }
        }
    }
}

TEST(multipliers_never_exceed_one) {
    Matrix a = random_matrix(15, 0.8, 7);
    Lu f(a);
    for (std::size_t i = 0; i < 15; ++i) {
        for (std::size_t j = 0; j < i; ++j) CHECK(std::fabs(f.l(i, j)) <= 1.0 + 1e-12);
    }
}

TEST(solve_random_many_sizes) {
    for (std::size_t n : {3u, 5u, 8u, 25u, 40u}) {
        Matrix a = random_matrix(n, 0.9, unsigned(n));
        std::vector<double> b(n);
        for (std::size_t i = 0; i < n; ++i) b[i] = double(i) - 2.5;
        CHECK(relative_residual(a, Lu(a).solve(b), b) < 1e-10);
    }
}

TEST(solve_cyclic_permutation_matrix) {
    Matrix a(4);
    a(0, 1) = a(1, 2) = a(2, 3) = a(3, 0) = 0.5;
    std::vector<double> x = Lu(a).solve({1.0, 2.0, 3.0, 4.0});
    CHECK_NEAR(x[0], 8.0, 1e-12);
    CHECK_NEAR(x[1], 2.0, 1e-12);
    CHECK_NEAR(x[2], 4.0, 1e-12);
    CHECK_NEAR(x[3], 6.0, 1e-12);
    CHECK_NEAR(Lu(a).determinant(), -0.0625, 1e-12);
}

TEST(determinant_matches_cofactors) {
    for (std::size_t n : {2u, 3u, 4u, 6u}) {
        Matrix a = random_matrix(n, 1.0, unsigned(50 + n));
        CHECK_NEAR(Lu(a).determinant(), cofactor_det(a), 1e-10);
    }
}

TEST(tiny_scale_is_not_singular) {
    Matrix a = random_matrix(6, 1e-20, 11);
    std::vector<double> b{1e-20, 2e-20, 3e-20, 4e-20, 5e-20, 6e-20};
    CHECK(relative_residual(a, Lu(a).solve(b), b) < 1e-10);
}

TEST(huge_scale_singular_is_detected) {
    int threw = 0;
    for (unsigned seed = 12; seed < 32; ++seed) {
        Matrix a = random_matrix(5, 1e10, seed);
        for (std::size_t j = 0; j < 5; ++j) a(3, j) = a(0, j) + 0.7 * a(1, j) - 0.3 * a(2, j);
        try {
            Lu f(a);
        } catch (const std::domain_error&) {
            ++threw;
        }
    }
    CHECK_EQ(threw, 20);
}

TEST(rejects_zero_matrix_and_bad_length) {
    int threw = 0;
    try {
        Lu f{Matrix(3)};
    } catch (const std::domain_error&) {
        ++threw;
    }
    Lu g{Matrix(2, {1.0, 0.0, 0.0, 1.0})};
    try {
        g.solve({1.0, 2.0, 3.0});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 2);
}

TEST_MAIN
