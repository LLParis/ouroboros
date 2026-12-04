#include "pca.hpp"

#include <cmath>

#include "eigen.hpp"
#include "stats.hpp"

PcaModel fit_pca(const Mat& X, PcaOptions options) {
    if (X.rows < 2 || X.cols == 0) throw std::invalid_argument("fit_pca: need two observations and a feature");
    const std::size_t d = X.cols;
    if (options.components > d) throw std::invalid_argument("fit_pca: more components than features");
    const std::size_t k = options.components == 0 ? d : options.components;

    PcaModel model;
    model.whiten = options.whiten;
    model.mean = column_means(X);
    const EigenResult eig = symmetric_eigen(covariance(X));
    model.components = Mat(k, d);
    model.explained_variance.resize(k);
    model.explained_ratio.assign(k, 0.0);
    for (std::size_t i = 0; i < k; ++i) {
        model.explained_variance[i] = eig.values[i] > 0.0 ? eig.values[i] : 0.0;
        for (std::size_t j = 0; j < d; ++j) model.components.at(i, j) = eig.vectors.at(j, i);
    }
    double total = 0.0;
    for (std::size_t i = 0; i < d; ++i) total += eig.values[i] > 0.0 ? eig.values[i] : 0.0;
    if (total > 0.0) {
        for (std::size_t i = 0; i < k; ++i) model.explained_ratio[i] = model.explained_variance[i] / total;
    }
    return model;
}

namespace {

// The factor by which a coordinate along axis j is divided when whitening.
double whitening_scale(const PcaModel& model, std::size_t j) {
    if (!model.whiten) return 1.0;
    if (!(model.explained_variance[j] > 0.0)) throw std::domain_error("pca: cannot whiten an axis without variance");
    return std::sqrt(model.explained_variance[j]);
}

}  // namespace

Mat pca_transform(const PcaModel& model, const Mat& X) {
    const std::size_t d = model.components.cols, k = model.components.rows;
    if (X.cols != d) throw std::invalid_argument("pca_transform: wrong number of features");
    Mat scores(X.rows, k);
    for (std::size_t j = 0; j < k; ++j) {
        const double scale = whitening_scale(model, j);
        for (std::size_t i = 0; i < X.rows; ++i) {
            double sum = 0.0;
            for (std::size_t c = 0; c < d; ++c) sum += (X.at(i, c) - model.mean[c]) * model.components.at(j, c);
            scores.at(i, j) = sum / scale;
        }
    }
    return scores;
}

Mat pca_inverse(const PcaModel& model, const Mat& scores) {
    const std::size_t d = model.components.cols, k = model.components.rows;
    if (scores.cols != k) throw std::invalid_argument("pca_inverse: wrong number of components");
    Mat X(scores.rows, d);
    for (std::size_t i = 0; i < scores.rows; ++i)
        for (std::size_t c = 0; c < d; ++c) X.at(i, c) = model.mean[c];
    for (std::size_t j = 0; j < k; ++j) {
        const double scale = whitening_scale(model, j);
        for (std::size_t i = 0; i < scores.rows; ++i) {
            const double coordinate = scores.at(i, j) * scale;
            for (std::size_t c = 0; c < d; ++c) X.at(i, c) += coordinate * model.components.at(j, c);
        }
    }
    return X;
}
