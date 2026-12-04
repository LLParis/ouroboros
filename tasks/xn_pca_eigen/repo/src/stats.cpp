#include "stats.hpp"

#include <cmath>

std::vector<double> column_means(const Mat& X) {
    if (X.rows == 0 || X.cols == 0) throw std::invalid_argument("column_means: empty data");
    std::vector<double> mean(X.cols, 0.0);
    for (std::size_t i = 0; i < X.rows; ++i)
        for (std::size_t j = 0; j < X.cols; ++j) mean[j] += X.at(i, j);
    for (double& m : mean) m /= static_cast<double>(X.rows);
    return mean;
}

Mat covariance(const Mat& X) {
    if (X.rows < 2 || X.cols == 0) throw std::invalid_argument("covariance: need two observations and a feature");
    const std::vector<double> mean = column_means(X);
    const double denom = static_cast<double>(X.rows);
    Mat C(X.cols, X.cols);
    for (std::size_t j = 0; j < X.cols; ++j) {
        for (std::size_t k = j; k < X.cols; ++k) {
            double sum = 0.0;
            for (std::size_t i = 0; i < X.rows; ++i) sum += X.at(i, j) * X.at(i, k);
            sum -= static_cast<double>(X.rows) * mean[j] * mean[k];
            C.at(j, k) = sum / denom;
            C.at(k, j) = C.at(j, k);
        }
    }
    return C;
}

Mat correlation(const Mat& X) {
    const Mat C = covariance(X);
    Mat R(C.rows, C.cols);
    for (std::size_t j = 0; j < C.rows; ++j) {
        if (!(C.at(j, j) > 0.0)) throw std::domain_error("correlation: a column has zero variance");
    }
    for (std::size_t j = 0; j < C.rows; ++j) {
        for (std::size_t k = 0; k < C.cols; ++k) {
            R.at(j, k) = j == k ? 1.0 : C.at(j, k) / std::sqrt(C.at(j, j) * C.at(k, k));
        }
    }
    return R;
}

