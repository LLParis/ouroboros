#include "attention.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

std::vector<double> softmax(const std::vector<double>& logits) {
    const double shift = *std::max_element(logits.begin(), logits.end());
    std::vector<double> p(logits.size());
    double total = 0.0;
    for (std::size_t i = 0; i < logits.size(); ++i) {
        p[i] = std::exp(logits[i] - shift);
        total += p[i];
    }
    for (double& x : p) x /= total;
    return p;
}

double cross_entropy(const std::vector<double>& logits, std::size_t target) {
    const double shift = *std::max_element(logits.begin(), logits.end());
    double total = 0.0;
    for (double x : logits) total += std::exp(x - shift);
    return shift + std::log(total) - logits.at(target);
}

Mat attention(const Mat& q, const Mat& k, const Mat& v, const Mat* mask) {
    const std::size_t m = q.rows, n = k.rows, d = q.cols;
    if (k.cols != d || v.rows != n || (mask && (mask->rows != m || mask->cols != n))) {
        throw std::invalid_argument("shape mismatch");
    }
    Mat out(m, v.cols);
    for (std::size_t i = 0; i < m; ++i) {
        std::vector<double> scores(n, -std::numeric_limits<double>::infinity());
        bool any = false;
        for (std::size_t j = 0; j < n; ++j) {
            if (mask && (*mask)(i, j) == 0.0) continue;
            double s = 0.0;
            for (std::size_t c = 0; c < d; ++c) s += q(i, c) * k(j, c);
            scores[j] = s / std::sqrt(double(d));
            any = true;
        }
        if (!any) continue;
        const std::vector<double> w = softmax(scores);
        for (std::size_t j = 0; j < n; ++j) {
            for (std::size_t c = 0; c < v.cols; ++c) out(i, c) += w[j] * v(j, c);
        }
    }
    return out;
}

Mat multi_head(const Mat& q, const Mat& k, const Mat& v, std::size_t heads, const Mat* mask) {
    if (heads == 0 || q.cols % heads != 0 || v.cols % heads != 0) throw std::invalid_argument("bad head count");
    const std::size_t dw = q.cols / heads, ew = v.cols / heads;
    Mat out(q.rows, v.cols);
    for (std::size_t h = 0; h < heads; ++h) {
        Mat qh(q.rows, dw), kh(k.rows, dw), vh(v.rows, ew);
        for (std::size_t r = 0; r < q.rows; ++r)
            for (std::size_t c = 0; c < dw; ++c) qh(r, c) = q(r, h * dw + c);
        for (std::size_t r = 0; r < k.rows; ++r)
            for (std::size_t c = 0; c < dw; ++c) kh(r, c) = k(r, h * dw + c);
        for (std::size_t r = 0; r < v.rows; ++r)
            for (std::size_t c = 0; c < ew; ++c) vh(r, c) = v(r, h * ew + c);
        const Mat oh = attention(qh, kh, vh, mask);
        for (std::size_t r = 0; r < q.rows; ++r)
            for (std::size_t c = 0; c < ew; ++c) out(r, h * ew + c) = oh(r, c);
    }
    return out;
}
