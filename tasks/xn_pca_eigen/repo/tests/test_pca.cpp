#include <cmath>
#include <stdexcept>

#include "eigen.hpp"
#include "mini_test.hpp"
#include "pca.hpp"
#include "stats.hpp"

// Four points on the axes: variance 2/3 along x and 8/3 along y.
static Mat cross() { return Mat::of(4, 2, {1.0, 0.0, -1.0, 0.0, 0.0, 2.0, 0.0, -2.0}); }

TEST(means_and_covariance_of_the_cross) {
    const Mat X = cross();
    const std::vector<double> mean = column_means(X);
    CHECK_NEAR(mean[0], 0.0, 1e-12);
    CHECK_NEAR(mean[1], 0.0, 1e-12);
    const Mat C = covariance(X);
    CHECK_NEAR(C.at(0, 0), 2.0 / 3.0, 1e-12);
    CHECK_NEAR(C.at(1, 1), 8.0 / 3.0, 1e-12);
    CHECK_NEAR(C.at(0, 1), 0.0, 1e-12);
    CHECK_NEAR(C.at(1, 0), 0.0, 1e-12);
}

TEST(covariance_of_correlated_columns) {
    const Mat X = Mat::of(3, 2, {1.0, 2.0, 2.0, 4.0, 3.0, 9.0});
    const Mat C = covariance(X);
    CHECK_NEAR(C.at(0, 0), 1.0, 1e-12);
    CHECK_NEAR(C.at(0, 1), 3.5, 1e-12);
    CHECK_NEAR(C.at(1, 1), 13.0, 1e-12);
    const Mat R = correlation(X);
    CHECK_NEAR(R.at(0, 0), 1.0, 0.0);
    CHECK_NEAR(R.at(0, 1), 3.5 / std::sqrt(13.0), 1e-12);
}

TEST(eigenvalues_of_a_two_by_two_matrix) {
    const EigenResult e = symmetric_eigen(Mat::of(2, 2, {2.0, 1.0, 1.0, 2.0}));
    CHECK_NEAR(e.values[0], 3.0, 1e-12);
    CHECK_NEAR(e.values[1], 1.0, 1e-12);
    // Eigenvectors (1, 1) / sqrt 2 and (1, -1) / sqrt 2, checked up to sign.
    const double h = std::sqrt(0.5);
    CHECK_NEAR(std::fabs(e.vectors.at(0, 0)), h, 1e-12);
    CHECK_NEAR(std::fabs(e.vectors.at(1, 0)), h, 1e-12);
    CHECK(e.vectors.at(0, 0) * e.vectors.at(1, 0) > 0.0);
    CHECK(e.vectors.at(0, 1) * e.vectors.at(1, 1) < 0.0);
}

TEST(eigenvectors_follow_their_eigenvalues) {
    const EigenResult e = symmetric_eigen(Mat::of(3, 3, {1.0, 0.0, 0.0, 0.0, 5.0, 0.0, 0.0, 0.0, 3.0}));
    CHECK_NEAR(e.values[0], 5.0, 1e-12);
    CHECK_NEAR(e.values[1], 3.0, 1e-12);
    CHECK_NEAR(e.values[2], 1.0, 1e-12);
    CHECK_NEAR(std::fabs(e.vectors.at(1, 0)), 1.0, 1e-12);
    CHECK_NEAR(std::fabs(e.vectors.at(2, 1)), 1.0, 1e-12);
    CHECK_NEAR(std::fabs(e.vectors.at(0, 2)), 1.0, 1e-12);
    CHECK_NEAR(e.vectors.at(0, 0), 0.0, 1e-12);
}

TEST(principal_axes_of_the_cross) {
    const PcaModel model = fit_pca(cross(), PcaOptions{});
    CHECK_EQ(model.components.rows, std::size_t(2));
    CHECK_NEAR(model.explained_variance[0], 8.0 / 3.0, 1e-12);
    CHECK_NEAR(model.explained_variance[1], 2.0 / 3.0, 1e-12);
    CHECK_NEAR(model.explained_ratio[0], 0.8, 1e-12);
    CHECK_NEAR(model.explained_ratio[1], 0.2, 1e-12);
    CHECK_NEAR(std::fabs(model.components.at(0, 1)), 1.0, 1e-12);
    CHECK_NEAR(std::fabs(model.components.at(1, 0)), 1.0, 1e-12);
    CHECK_NEAR(model.components.at(0, 0), 0.0, 1e-12);
}

TEST(scores_are_measured_from_the_mean) {
    // The cross moved to the center (10, 20).
    Mat X = cross();
    for (std::size_t i = 0; i < 4; ++i) {
        X.at(i, 0) += 10.0;
        X.at(i, 1) += 20.0;
    }
    const PcaModel model = fit_pca(X, PcaOptions{});
    CHECK_NEAR(model.mean[0], 10.0, 1e-12);
    CHECK_NEAR(model.mean[1], 20.0, 1e-12);
    const Mat scores = pca_transform(model, X);
    CHECK_EQ(scores.rows, std::size_t(4));
    CHECK_EQ(scores.cols, std::size_t(2));
    CHECK_NEAR(std::fabs(scores.at(0, 1)), 1.0, 1e-12);
    CHECK_NEAR(scores.at(0, 0), 0.0, 1e-12);
    CHECK_NEAR(std::fabs(scores.at(2, 0)), 2.0, 1e-12);
    CHECK_NEAR(scores.at(2, 1), 0.0, 1e-12);
    CHECK_NEAR(scores.at(2, 0) + scores.at(3, 0), 0.0, 1e-12);
}

TEST(points_on_a_line_have_one_axis) {
    const Mat X = Mat::of(3, 2, {0.0, 0.0, 2.0, 2.0, 4.0, 4.0});
    const PcaModel model = fit_pca(X, PcaOptions{});
    CHECK_NEAR(model.explained_variance[0], 8.0, 1e-12);
    CHECK_NEAR(model.explained_variance[1], 0.0, 1e-12);
    CHECK_NEAR(model.explained_ratio[0], 1.0, 1e-12);
    const Mat scores = pca_transform(model, X);
    CHECK_NEAR(std::fabs(scores.at(0, 0)), 2.0 * std::sqrt(2.0), 1e-12);
    CHECK_NEAR(scores.at(1, 0), 0.0, 1e-12);
    CHECK_NEAR(scores.at(0, 1), 0.0, 1e-12);
}

TEST(inverse_restores_the_data) {
    const Mat X = Mat::of(4, 2, {1.0, 2.0, 3.0, -1.0, 0.5, 0.25, -2.0, 4.0});
    const PcaModel model = fit_pca(X, PcaOptions{});
    const Mat back = pca_inverse(model, pca_transform(model, X));
    for (std::size_t e = 0; e < X.a.size(); ++e) CHECK_NEAR(back.a[e], X.a[e], 1e-12);
}

TEST(rejects_bad_arguments) {
    int n = 0;
    try {
        covariance(Mat::of(1, 2, {1.0, 2.0}));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        symmetric_eigen(Mat(2, 3));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        PcaOptions options;
        options.components = 3;
        fit_pca(cross(), options);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        const PcaModel model = fit_pca(cross(), PcaOptions{});
        pca_transform(model, Mat(2, 3));
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 4);
}

TEST_MAIN

