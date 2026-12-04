#include "attention.hpp"

#include <cmath>
#include <stdexcept>
#include <vector>

#include "softmax.hpp"

namespace {

void check_shapes(const Mat& X, const AttnParams& p, std::size_t n_valid) {
    if (X.rows == 0 || X.cols == 0) throw std::invalid_argument("attention: empty input");
    if (n_valid > X.rows) throw std::invalid_argument("attention: n_valid exceeds the sequence length");
    if (p.Wq.rows != X.cols || p.Wk.rows != X.cols || p.Wv.rows != X.cols)
        throw std::invalid_argument("attention: projection rows must equal the model width");
    if (p.Wq.cols != p.Wk.cols || p.Wq.cols == 0)
        throw std::invalid_argument("attention: query and key widths must match and be positive");
    if (p.Wo.rows != p.Wv.cols) throw std::invalid_argument("attention: output projection rows");
}

// allowed[i * n + j] != 0 when token i may attend to token j.
std::vector<char> attention_mask(std::size_t n, std::size_t n_valid, bool causal) {
    std::vector<char> allowed(n * n, 0);
    const std::size_t limit = n_valid;
    for (std::size_t i = 0; i < limit; ++i) {
        for (std::size_t j = 0; j < limit; ++j) {
            if (!causal || j <= i) allowed[i * n + j] = 1;
        }
    }
    return allowed;
}

void scale_in_place(Mat& M, double factor) {
    for (double& v : M.a) v *= factor;
}

}  // namespace

AttnOut attention_forward(const Mat& X, const AttnParams& p, std::size_t n_valid, bool causal) {
    check_shapes(X, p, n_valid);
    AttnOut out;
    out.X = X;
    out.n_valid = n_valid;
    out.causal = causal;
    out.Q = matmul(X, p.Wq);
    out.K = matmul(X, p.Wk);
    out.V = matmul(X, p.Wv);
    Mat S = matmul_nt(out.Q, out.K);
    scale_in_place(S, 1.0 / std::sqrt(static_cast<double>(p.Wq.cols)));
    out.A = masked_softmax(S, attention_mask(X.rows, n_valid, causal));
    out.Z = matmul(out.A, out.V);
    out.Y = matmul(out.Z, p.Wo);
    return out;
}

AttnGrads attention_backward(const AttnOut& fwd, const AttnParams& p, const Mat& dY) {
    if (dY.rows != fwd.Y.rows || dY.cols != fwd.Y.cols)
        throw std::invalid_argument("attention_backward: dY shape");
    const double scale = 1.0 / std::sqrt(static_cast<double>(p.Wq.cols));
    AttnGrads g;

    // Output projection.
    g.dWo = matmul_tn(fwd.Z, dY);
    const Mat dZ = matmul_nt(dY, p.Wo);

    // Mixing of the values by the attention weights.
    const Mat dA = matmul_nt(dZ, fwd.V);
    const Mat dV = matmul_tn(fwd.A, dZ);

    // Scores.
    Mat dS = softmax_backward(fwd.A, dA);
    scale_in_place(dS, scale);
    const Mat dQ = matmul(dS, fwd.K);
    const Mat dK = matmul_tn(dS, fwd.Q);

    // Projections.
    g.dWq = matmul_tn(fwd.X, dQ);
    g.dWk = matmul_tn(fwd.X, dK);
    g.dWv = matmul_tn(fwd.X, dV);

    // Input.
    g.dX = matmul_nt(dQ, p.Wq);
    g.dX = add(g.dX, matmul_nt(dK, p.Wk));
    g.dX = add(g.dX, matmul_nt(dV, p.Wv));
    return g;
}

