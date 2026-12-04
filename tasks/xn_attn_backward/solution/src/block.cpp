#include "block.hpp"

#include <stdexcept>

BlockResult block_loss(const Mat& X, const Mat& T, const AttnParams& p, std::size_t n_valid, bool causal) {
    if (n_valid == 0) throw std::invalid_argument("block_loss: no real tokens");
    if (T.rows != X.rows || T.cols != X.cols) throw std::invalid_argument("block_loss: target shape");
    if (p.Wo.cols != X.cols) throw std::invalid_argument("block_loss: output width must equal model width");
    const AttnOut fwd = attention_forward(X, p, n_valid, causal);

    BlockResult result;
    result.H = add(X, fwd.Y);
    const double count = static_cast<double>(n_valid * X.cols);
    Mat dH(X.rows, X.cols);
    double sum = 0.0;
    for (std::size_t i = 0; i < n_valid; ++i) {
        for (std::size_t c = 0; c < X.cols; ++c) {
            const double diff = result.H.at(i, c) - T.at(i, c);
            sum += diff * diff;
            dH.at(i, c) = diff / count;
        }
    }
    result.loss = sum / (2.0 * count);
    result.grads = attention_backward(fwd, p, dH);
    result.grads.dX = add(result.grads.dX, dH);
    return result;
}
