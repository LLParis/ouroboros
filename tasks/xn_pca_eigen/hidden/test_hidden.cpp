#include <cmath>
#include <cstdint>
#include <stdexcept>

#include "eigen.hpp"
#include "mini_test.hpp"
#include "pca.hpp"
#include "stats.hpp"

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

// Fixed scrambled values in [-1, 1).
static Mat scrambled(std::size_t r, std::size_t c, std::uint64_t seed) {
    Mat m(r, c);
    std::uint64_t s = seed * 2654435761ULL + 2718;
    for (double& v : m.a) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        v = double((s >> 33) % 2000) / 1000.0 - 1.0;
    }
    return m;
}

static Mat symmetric(std::size_t n, std::uint64_t seed) {
    Mat A = scrambled(n, n, seed);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < i; ++j) A.at(i, j) = A.at(j, i);
    return A;
}

// Checks every requirement of eigen.hpp on a decomposition of A.
static void check_decomposition(const Mat& A, const EigenResult& e) {
    const std::size_t n = A.rows;
    CHECK_EQ(e.values.size(), n);
    CHECK_EQ(e.vectors.rows, n);
    CHECK_EQ(e.vectors.cols, n);
    double scale = 1.0;
    for (double v : A.a) scale = std::fmax(scale, std::fabs(v));
    for (std::size_t i = 0; i + 1 < n; ++i) CHECK(e.values[i] >= e.values[i + 1]);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t r = 0; r < n; ++r) {
            long double av = 0.0L;
            for (std::size_t c = 0; c < n; ++c) av += static_cast<long double>(A.at(r, c)) * e.vectors.at(c, i);
            CHECK_NEAR(static_cast<double>(av), e.values[i] * e.vectors.at(r, i), 1e-10 * scale);
        }
        for (std::size_t j = 0; j < n; ++j) {
            long double dot = 0.0L;
            for (std::size_t r = 0; r < n; ++r) dot += static_cast<long double>(e.vectors.at(r, i)) * e.vectors.at(r, j);
            CHECK_NEAR(static_cast<double>(dot), i == j ? 1.0 : 0.0, 1e-12);
        }
        // Sign rule.
        for (std::size_t r = 0; r < n; ++r) {
            if (std::fabs(e.vectors.at(r, i)) > 1e-9) {
                CHECK(e.vectors.at(r, i) > 0.0);
                break;
            }
        }
    }
}

TEST(known_three_by_three_decomposition) {
    const Mat A = Mat::of(3, 3, {2.0, 0.0, 0.0, 0.0, 3.0, 4.0, 0.0, 4.0, 9.0});
    const EigenResult e = symmetric_eigen(A);
    check_decomposition(A, e);
    const double r5 = std::sqrt(5.0);
    CHECK_NEAR(e.values[0], 11.0, 1e-10);
    CHECK_NEAR(e.values[1], 2.0, 1e-10);
    CHECK_NEAR(e.values[2], 1.0, 1e-10);
    const double want[9] = {0.0, 1.0, 0.0, 1.0 / r5, 0.0, 2.0 / r5, 2.0 / r5, 0.0, -1.0 / r5};
    for (std::size_t k = 0; k < 9; ++k) CHECK_NEAR(e.vectors.a[k], want[k], 1e-10);
}

TEST(signs_are_normalized) {
    // Eigenvectors (1, 1) / sqrt 2 for 3 and (1, -1) / sqrt 2 for -1.
    const EigenResult e = symmetric_eigen(Mat::of(2, 2, {1.0, 2.0, 2.0, 1.0}));
    const double h = std::sqrt(0.5);
    CHECK_NEAR(e.values[0], 3.0, 1e-12);
    CHECK_NEAR(e.values[1], -1.0, 1e-12);
    CHECK_NEAR(e.vectors.at(0, 0), h, 1e-12);
    CHECK_NEAR(e.vectors.at(1, 0), h, 1e-12);
    CHECK_NEAR(e.vectors.at(0, 1), h, 1e-12);
    CHECK_NEAR(e.vectors.at(1, 1), -h, 1e-12);
    const EigenResult f = symmetric_eigen(Mat::of(2, 2, {-1.0, -2.0, -2.0, -1.0}));
    CHECK_NEAR(f.values[0], 1.0, 1e-12);
    CHECK_NEAR(f.vectors.at(0, 0), h, 1e-12);
    CHECK_NEAR(f.vectors.at(1, 0), -h, 1e-12);
    CHECK_NEAR(f.vectors.at(0, 1), h, 1e-12);
    CHECK_NEAR(f.vectors.at(1, 1), h, 1e-12);
    const EigenResult one = symmetric_eigen(Mat::of(1, 1, {-7.0}));
    CHECK_EQ(one.values[0], -7.0);
    CHECK_EQ(one.vectors.at(0, 0), 1.0);
}

TEST(random_symmetric_matrices_of_many_sizes) {
    for (std::size_t n = 1; n <= 9; ++n) {
        const Mat A = symmetric(n, 40 + n);
        const EigenResult e = symmetric_eigen(A);
        check_decomposition(A, e);
        double trace = 0.0, sum = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            trace += A.at(i, i);
            sum += e.values[i];
        }
        CHECK_NEAR(sum, trace, 1e-10);
    }
}

TEST(matrices_that_need_many_rotations) {
    // The 6 x 6 Hilbert matrix: positive definite, eigenvalues spread over
    // eight orders of magnitude.
    Mat H(6, 6);
    for (std::size_t i = 0; i < 6; ++i)
        for (std::size_t j = 0; j < 6; ++j) H.at(i, j) = 1.0 / double(i + j + 1);
    const EigenResult e = symmetric_eigen(H);
    check_decomposition(H, e);
    CHECK_NEAR(e.values[0], 1.6188998589243389, 1e-10);
    CHECK(e.values[5] > 0.0);
    CHECK(e.values[5] < 2e-7);
    // A large scale.
    Mat B = symmetric(5, 77);
    for (double& v : B.a) v *= 1e6;
    check_decomposition(B, symmetric_eigen(B));
}

TEST(repeated_eigenvalues) {
    const Mat I = Mat::of(3, 3, {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0});
    check_decomposition(I, symmetric_eigen(I));
    // 2 * I + ones: eigenvalue 6 once and 2 three times.
    Mat A(4, 4);
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t j = 0; j < 4; ++j) A.at(i, j) = i == j ? 3.0 : 1.0;
    const EigenResult e = symmetric_eigen(A);
    check_decomposition(A, e);
    CHECK_NEAR(e.values[0], 6.0, 1e-10);
    for (std::size_t i = 1; i < 4; ++i) CHECK_NEAR(e.values[i], 2.0, 1e-10);
    for (std::size_t r = 0; r < 4; ++r) CHECK_NEAR(e.vectors.at(r, 0), 0.5, 1e-10);
    const Mat Z(3, 3);
    const EigenResult z = symmetric_eigen(Z);
    check_decomposition(Z, z);
    CHECK_EQ(z.values[0], 0.0);
}

TEST(asymmetric_and_malformed_matrices_are_rejected) {
    int n = 0;
    n += throws<std::invalid_argument>([] { symmetric_eigen(Mat::of(2, 2, {1.0, 2.0, 3.0, 4.0})); });
    n += throws<std::invalid_argument>([] { symmetric_eigen(Mat::of(3, 3, {1.0, 0.0, 0.0, 0.0, 1.0, 1e-6, 0.0, 0.0, 1.0})); });
    n += throws<std::invalid_argument>([] { symmetric_eigen(Mat()); });
    n += throws<std::invalid_argument>([] { symmetric_eigen(Mat(3, 2)); });
    CHECK_EQ(n, 4);
    // Asymmetry within the stated tolerance is accepted.
    const EigenResult e = symmetric_eigen(Mat::of(2, 2, {2.0, 1.0, 1.0 + 1e-12, 2.0}));
    CHECK_NEAR(e.values[0], 3.0, 1e-9);
}

TEST(covariance_ignores_a_huge_common_offset) {
    const Mat U = scrambled(40, 3, 5);
    Mat X = U;
    for (std::size_t i = 0; i < X.rows; ++i) {
        X.at(i, 0) += 1e8;
        X.at(i, 1) += 1e8;
        X.at(i, 2) -= 3e8;
    }
    const Mat want = covariance(U), got = covariance(X);
    for (std::size_t e = 0; e < 9; ++e) CHECK_NEAR(got.a[e], want.a[e], 1e-6 * std::fabs(want.a[e]) + 1e-9);
    for (std::size_t j = 0; j < 3; ++j) CHECK(got.at(j, j) > 0.0);
    const Mat R = correlation(X), Rw = correlation(U);
    for (std::size_t e = 0; e < 9; ++e) CHECK_NEAR(R.a[e], Rw.a[e], 1e-6);
}

TEST(covariance_matches_the_definition) {
    const Mat X = scrambled(12, 4, 9);
    const Mat C = covariance(X);
    const std::vector<double> mean = column_means(X);
    for (std::size_t j = 0; j < 4; ++j) {
        for (std::size_t k = 0; k < 4; ++k) {
            long double sum = 0.0L;
            for (std::size_t i = 0; i < 12; ++i)
                sum += (static_cast<long double>(X.at(i, j)) - mean[j]) * (static_cast<long double>(X.at(i, k)) - mean[k]);
            CHECK_NEAR(C.at(j, k), static_cast<double>(sum / 11.0L), 1e-12);
            CHECK(C.at(j, k) == C.at(k, j));
        }
    }
    const Mat two = covariance(Mat::of(2, 1, {1.0, 4.0}));
    CHECK_NEAR(two.at(0, 0), 4.5, 1e-12);
    const Mat R = correlation(X);
    for (std::size_t j = 0; j < 4; ++j) {
        CHECK_EQ(R.at(j, j), 1.0);
        for (std::size_t k = 0; k < 4; ++k) CHECK_NEAR(R.at(j, k), C.at(j, k) / std::sqrt(C.at(j, j) * C.at(k, k)), 1e-12);
    }
    int n = 0;
    n += throws<std::domain_error>([] { correlation(Mat::of(3, 2, {1.0, 5.0, 2.0, 5.0, 3.0, 5.0})); });
    n += throws<std::invalid_argument>([] { covariance(Mat(0, 3)); });
    n += throws<std::invalid_argument>([] { covariance(Mat(3, 0)); });
    n += throws<std::invalid_argument>([] { column_means(Mat(0, 2)); });
    n += throws<std::invalid_argument>([] { correlation(Mat::of(1, 1, {1.0})); });
    CHECK_EQ(n, 5);
}

// A data set with clearly different variances along three tilted axes.
static Mat tilted_data() {
    const Mat U = scrambled(30, 3, 12);
    Mat X(30, 3);
    for (std::size_t i = 0; i < 30; ++i) {
        const double a = 5.0 * U.at(i, 0), b = 1.5 * U.at(i, 1), c = 0.2 * U.at(i, 2);
        X.at(i, 0) = 0.6 * a - 0.8 * b + 7.0;
        X.at(i, 1) = 0.8 * a + 0.6 * b - 3.0;
        X.at(i, 2) = c + 0.3 * a + 1.0;
    }
    return X;
}

TEST(scores_have_the_documented_signs_and_variances) {
    const Mat X = tilted_data();
    const PcaModel model = fit_pca(X, PcaOptions{});
    const EigenResult eig = symmetric_eigen(covariance(X));
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK_NEAR(model.explained_variance[i], eig.values[i], 1e-12);
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(model.components.at(i, j), eig.vectors.at(j, i), 1e-12);
        // First significant component of every axis is positive.
        for (std::size_t j = 0; j < 3; ++j) {
            if (std::fabs(model.components.at(i, j)) > 1e-9) {
                CHECK(model.components.at(i, j) > 0.0);
                break;
            }
        }
    }
    const Mat S = pca_transform(model, X);
    const Mat C = covariance(S);
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(C.at(i, j), i == j ? model.explained_variance[i] : 0.0, 1e-10);
    }
    const std::vector<double> mean = column_means(S);
    for (double m : mean) CHECK_NEAR(m, 0.0, 1e-12);
    CHECK_NEAR(model.explained_ratio[0] + model.explained_ratio[1] + model.explained_ratio[2], 1.0, 1e-12);
    // A new observation: the mean itself has zero scores.
    const Mat center = Mat::of(1, 3, {model.mean[0], model.mean[1], model.mean[2]});
    const Mat zero = pca_transform(model, center);
    for (double v : zero.a) CHECK_NEAR(v, 0.0, 1e-12);
}

TEST(explained_ratio_refers_to_the_total_variance) {
    const Mat X = tilted_data();
    const PcaModel full = fit_pca(X, PcaOptions{});
    for (std::size_t k = 1; k <= 2; ++k) {
        PcaOptions options;
        options.components = k;
        const PcaModel part = fit_pca(X, options);
        CHECK_EQ(part.components.rows, k);
        CHECK_EQ(part.components.cols, std::size_t(3));
        CHECK_EQ(part.explained_variance.size(), k);
        CHECK_EQ(part.explained_ratio.size(), k);
        double sum = 0.0;
        for (std::size_t i = 0; i < k; ++i) {
            CHECK_NEAR(part.explained_ratio[i], full.explained_ratio[i], 1e-12);
            CHECK_NEAR(part.explained_variance[i], full.explained_variance[i], 1e-12);
            sum += part.explained_ratio[i];
        }
        CHECK(sum < 1.0 - 1e-6);
    }
    const Mat C = covariance(X);
    const double total = C.at(0, 0) + C.at(1, 1) + C.at(2, 2);
    PcaOptions one;
    one.components = 1;
    CHECK_NEAR(fit_pca(X, one).explained_ratio[0], full.explained_variance[0] / total, 1e-12);
    // No variance at all: ratios are zero.
    const PcaModel flat = fit_pca(Mat::of(3, 2, {1.0, 2.0, 1.0, 2.0, 1.0, 2.0}), PcaOptions{});
    CHECK_EQ(flat.explained_ratio[0], 0.0);
    CHECK_EQ(flat.explained_ratio[1], 0.0);
    CHECK_EQ(flat.explained_variance[0], 0.0);
}

TEST(whitened_scores_have_unit_variance) {
    const Mat X = tilted_data();
    PcaOptions options;
    options.whiten = true;
    const PcaModel model = fit_pca(X, options);
    CHECK(model.whiten);
    const Mat S = pca_transform(model, X);
    const Mat C = covariance(S);
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(C.at(i, j), i == j ? 1.0 : 0.0, 1e-9);
    const PcaModel plain = fit_pca(X, PcaOptions{});
    const Mat P = pca_transform(plain, X);
    for (std::size_t i = 0; i < X.rows; ++i)
        for (std::size_t j = 0; j < 3; ++j) CHECK_NEAR(S.at(i, j) * std::sqrt(plain.explained_variance[j]), P.at(i, j), 1e-10);
    const Mat back = pca_inverse(model, S);
    for (std::size_t e = 0; e < X.a.size(); ++e) CHECK_NEAR(back.a[e], X.a[e], 1e-10);
    // An axis without variance cannot be whitened.
    const PcaModel line = fit_pca(Mat::of(3, 2, {0.0, 0.0, 2.0, 2.0, 4.0, 4.0}), options);
    CHECK_EQ(throws<std::domain_error>([&] { pca_transform(line, Mat::of(1, 2, {1.0, 1.0})); }), 1);
    PcaOptions first;
    first.whiten = true;
    first.components = 1;
    const PcaModel kept = fit_pca(Mat::of(3, 2, {0.0, 0.0, 2.0, 2.0, 4.0, 4.0}), first);
    const Mat s = pca_transform(kept, Mat::of(3, 2, {0.0, 0.0, 2.0, 2.0, 4.0, 4.0}));
    CHECK_NEAR(s.at(0, 0), -1.0, 1e-12);
    CHECK_NEAR(s.at(1, 0), 0.0, 1e-12);
    CHECK_NEAR(s.at(2, 0), 1.0, 1e-12);
}

TEST(fewer_components_project_onto_the_main_axes) {
    const Mat X = tilted_data();
    const PcaModel full = fit_pca(X, PcaOptions{});
    PcaOptions options;
    options.components = 2;
    const PcaModel model = fit_pca(X, options);
    const Mat S = pca_transform(model, X);
    CHECK_EQ(S.cols, std::size_t(2));
    const Mat back = pca_inverse(model, S);
    CHECK_EQ(back.cols, std::size_t(3));
    // The squared reconstruction error is the variance along the dropped axis.
    double error = 0.0;
    for (std::size_t e = 0; e < X.a.size(); ++e) error += (back.a[e] - X.a[e]) * (back.a[e] - X.a[e]);
    CHECK_NEAR(error / double(X.rows - 1), full.explained_variance[2], 1e-10);
    // Projecting twice changes nothing.
    const Mat again = pca_inverse(model, pca_transform(model, back));
    for (std::size_t e = 0; e < back.a.size(); ++e) CHECK_NEAR(again.a[e], back.a[e], 1e-10);
    // The residual is orthogonal to both kept axes.
    for (std::size_t i = 0; i < X.rows; ++i) {
        for (std::size_t j = 0; j < 2; ++j) {
            double dot = 0.0;
            for (std::size_t c = 0; c < 3; ++c) dot += (X.at(i, c) - back.at(i, c)) * model.components.at(j, c);
            CHECK_NEAR(dot, 0.0, 1e-10);
        }
    }
}

TEST(rejects_bad_arguments) {
    const Mat X = tilted_data();
    const PcaModel model = fit_pca(X, PcaOptions{});
    PcaOptions too_many;
    too_many.components = 4;
    int n = 0;
    n += throws<std::invalid_argument>([&] { fit_pca(X, too_many); });
    n += throws<std::invalid_argument>([] { fit_pca(Mat::of(1, 2, {1.0, 2.0}), PcaOptions{}); });
    n += throws<std::invalid_argument>([] { fit_pca(Mat(4, 0), PcaOptions{}); });
    n += throws<std::invalid_argument>([&] { pca_transform(model, Mat(2, 2)); });
    n += throws<std::invalid_argument>([&] { pca_inverse(model, Mat(2, 2)); });
    CHECK_EQ(n, 5);
    CHECK_EQ(pca_transform(model, Mat(0, 3)).rows, std::size_t(0));
    PcaOptions all;
    all.components = 3;
    CHECK_EQ(fit_pca(X, all).components.rows, std::size_t(3));
}

TEST_MAIN

