#include "lu.hpp"
#include "mini_test.hpp"

static double residual(const Matrix& a, const std::vector<double>& x, const std::vector<double>& b) {
    double worst = 0.0;
    for (std::size_t i = 0; i < a.n; ++i) {
        double sum = -b[i];
        for (std::size_t j = 0; j < a.n; ++j) sum += a(i, j) * x[j];
        worst = std::fmax(worst, std::fabs(sum));
    }
    return worst;
}

TEST(solve_without_pivoting) {
    Matrix a(2, {4.0, 1.0, 2.0, 3.0});
    std::vector<double> x = Lu(a).solve({6.0, 8.0});
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 2.0, 1e-12);
}

TEST(solve_swap_two_rows) {
    Matrix a(2, {0.0, 2.0, 3.0, 1.0});
    std::vector<double> x = Lu(a).solve({4.0, 5.0});
    CHECK_NEAR(x[0], 1.0, 1e-12);
    CHECK_NEAR(x[1], 2.0, 1e-12);
}

TEST(small_leading_entry) {
    Matrix a(2, {1e-10, 0.5, 0.5, 0.5});
    std::vector<double> b{0.5, 1.0};
    Lu f(a);
    CHECK_EQ(f.perm()[0], std::size_t(1));
    CHECK(residual(a, f.solve(b), b) < 1e-14);
}

TEST(solve_fractional_3x3) {
    Matrix a(3, {0.1, 0.2, 0.9, 0.9, 0.3, 0.2, 0.3, 0.8, 0.1});
    std::vector<double> b{1.0, -2.0, 0.5};
    CHECK(residual(a, Lu(a).solve(b), b) < 1e-12);
}

TEST(determinant_fractional_3x3) {
    Matrix a(3, {0.1, 0.2, 0.9, 0.9, 0.3, 0.2, 0.3, 0.8, 0.1});
    double expect = 0.1 * (0.3 * 0.1 - 0.2 * 0.8) - 0.2 * (0.9 * 0.1 - 0.2 * 0.3) + 0.9 * (0.9 * 0.8 - 0.3 * 0.3);
    CHECK_NEAR(Lu(a).determinant(), expect, 1e-12);
}

TEST_MAIN
