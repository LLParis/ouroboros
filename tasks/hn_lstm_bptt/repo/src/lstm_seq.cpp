#include "lstm_seq.hpp"

#include <algorithm>
#include <stdexcept>

Seq lstm_forward(const LstmParams& p, const Seq& x, const std::vector<std::size_t>& lengths, const Grid& h0,
                 const Grid& c0, SeqCache& cache) {
    const std::size_t T = x.T, B = x.B, H = p.hidden;
    if (x.K != p.input) throw std::invalid_argument("lstm: x has the wrong feature count");
    if (h0.rows != B || h0.cols != H || c0.rows != B || c0.cols != H) throw std::invalid_argument("lstm: bad initial state");
    if (!lengths.empty() && lengths.size() != B) throw std::invalid_argument("lstm: need one length per batch element");
    for (std::size_t len : lengths) {
        if (len > T) throw std::invalid_argument("lstm: length exceeds the number of steps");
    }
    cache.T = T;
    cache.B = B;
    cache.steps.assign(T * B, CellCache{});
    cache.real.assign(T * B, 0);
    Seq out(T, B, H);
    std::vector<double> h(H), c(H), next_h, next_c;
    for (std::size_t b = 0; b < B; ++b) {
        for (std::size_t k = 0; k < H; ++k) {
            h[k] = h0(0, k);
            c[k] = c0(b, k);
        }
        const std::size_t len = T;
        for (std::size_t t = 0; t < T; ++t) {
            if (t < len) {
                cell_forward(p, &x.v[x.flat(t, b, 0)], h, c, next_h, next_c, cache.steps[t * B + b]);
                h = next_h;
                c = next_c;
                cache.real[t * B + b] = 1;
            }
            for (std::size_t k = 0; k < H; ++k) out.at(t, b, k) = h[k];
        }
    }
    return out;
}

SeqGrads lstm_backward(LstmParams& p, const SeqCache& cache, const Seq& dout) {
    const std::size_t T = cache.T, B = cache.B, H = p.hidden;
    if (dout.T != T || dout.B != B || dout.K != H) throw std::invalid_argument("lstm: dout has the wrong shape");
    SeqGrads out;
    out.dx = Seq(T, B, p.input);
    out.dh0 = Grid(B, H);
    out.dc0 = Grid(B, H);
    std::vector<double> dh(H), dc(H), dx, dh_prev, dc_prev;
    for (std::size_t b = 0; b < B; ++b) {
        std::fill(dh.begin(), dh.end(), 0.0);
        std::fill(dc.begin(), dc.end(), 0.0);
        for (std::size_t t = T; t-- > 0;) {
            for (std::size_t k = 0; k < H; ++k) dh[k] = dout.at(t, b, k);
            if (!cache.real[t * B + b]) {
                std::fill(dh.begin(), dh.end(), 0.0);
                continue;
            }
            cell_backward(p, cache.steps[t * B + b], dh, dc, dx, dh_prev, dc_prev);
            for (std::size_t k = 0; k < p.input; ++k) out.dx.at(t, b, k) = dx[k];
            dh = dh_prev;
            dc = dc_prev;
        }
        for (std::size_t k = 0; k < H; ++k) {
            out.dh0(b, k) = dh[k];
            out.dc0(b, k) = dc[k];
        }
    }
    return out;
}
