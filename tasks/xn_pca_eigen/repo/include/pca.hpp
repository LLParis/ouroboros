#pragma once
#include <cstddef>
#include <vector>

#include "dense.hpp"

struct PcaOptions {
    std::size_t components = 0;  // number of principal axes to keep; 0 keeps all d
    bool whiten = false;         // see pca_transform
};

// Principal component analysis of a data set X (n observations in rows, d
// features in columns), based on the sample covariance of stats.hpp and the
// eigendecomposition of eigen.hpp (including its order and sign rules).
struct PcaModel {
    std::vector<double> mean;  // column means of the training data, d values
    // k x d. ROW i is the i-th principal axis: the unit eigenvector of the
    // covariance matrix with the i-th largest eigenvalue.
    Mat components;
    // k values: the variance of the training data along each kept axis (the
    // corresponding eigenvalue; never negative, a slightly negative computed
    // eigenvalue is reported as 0).
    std::vector<double> explained_variance;
    // k values: explained_variance[i] divided by the TOTAL variance of the
    // data, i.e. by the sum of the variances of all d features, whether or
    // not all axes are kept. All zeros if the total variance is 0.
    std::vector<double> explained_ratio;
    bool whiten = false;
};

// Fits the model. Throws std::invalid_argument if X has fewer than 2 rows or
// no columns, or if options.components > d.
PcaModel fit_pca(const Mat& X, PcaOptions options);

// Scores of the observations in X (any number of rows, d columns): an
// n x k matrix whose entry (i, j) is the coordinate of observation i,
// measured from the model's mean, along principal axis j. If the model was
// fitted with whiten == true, every coordinate is additionally divided by
// the standard deviation of the training data along that axis, so that the
// scores of the training data have unit sample variance in every column.
// Throws std::invalid_argument if X.cols != d, and std::domain_error if the
// model whitens and a kept axis has zero variance.
Mat pca_transform(const PcaModel& model, const Mat& X);

// Maps scores (n x k) back to the feature space (n x d): the point whose
// scores they are, within the affine subspace spanned by the kept axes
// through the mean. For k == d this is the exact inverse of pca_transform;
// for k < d, pca_inverse(pca_transform(X)) is the orthogonal projection of X
// onto that subspace. Whitening is undone.
// Throws std::invalid_argument if scores.cols != k.
Mat pca_inverse(const PcaModel& model, const Mat& scores);

