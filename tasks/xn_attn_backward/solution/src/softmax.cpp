#include "softmax.hpp"

#include <cmath>
#include <stdexcept>

Mat masked_softmax(const Mat& S, const std::vector<char>& allowed) {
    if (allowed.size() != S.rows * S.cols) throw std::invalid_argument("masked_softmax: mask size");
    Mat P(S.rows, S.cols);
    for (std::size_t i = 0; i < S.rows; ++i) {
        const char* ok = allowed.data() + i * S.cols;
        bool any = false;
        double top = 0.0;
        for (std::size_t j = 0; j < S.cols; ++j) {
            if (ok[j] && (!any || S.at(i, j) > top)) {
                top = S.at(i, j);
                any = true;
            }
        }
        if (!any) continue;
        double total = 0.0;
        for (std::size_t j = 0; j < S.cols; ++j) {
            if (ok[j]) total += std::exp(S.at(i, j) - top);
        }
        for (std::size_t j = 0; j < S.cols; ++j) {
            if (ok[j]) P.at(i, j) = std::exp(S.at(i, j) - top) / total;
        }
    }
    return P;
}

Mat softmax_backward(const Mat& P, const Mat& G) {
    if (P.rows != G.rows || P.cols != G.cols) throw std::invalid_argument("softmax_backward: shape mismatch");
    Mat D(P.rows, P.cols);
    for (std::size_t i = 0; i < P.rows; ++i) {
        double mean = 0.0;
        for (std::size_t j = 0; j < P.cols; ++j) mean += P.at(i, j) * G.at(i, j);
        for (std::size_t j = 0; j < P.cols; ++j) D.at(i, j) = P.at(i, j) * (G.at(i, j) - mean);
    }
    return D;
}

