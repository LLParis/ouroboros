#include "seq_loss.hpp"

#include <stdexcept>

SeqLoss masked_mse(const Seq& h, const Seq& target, const std::vector<std::size_t>& lengths) {
    if (!h.same_shape(target)) throw std::invalid_argument("loss: shapes differ");
    if (!lengths.empty() && lengths.size() != h.B) throw std::invalid_argument("loss: need one length per batch element");
    std::size_t count = 0;
    for (std::size_t b = 0; b < h.B; ++b) {
        const std::size_t len = lengths.empty() ? h.T : lengths[b];
        if (len > h.T) throw std::invalid_argument("loss: length exceeds the number of steps");
        count += len * h.K;
    }
    SeqLoss out;
    out.dh = Seq(h.T, h.B, h.K);
    if (count == 0) return out;
    const double denom = static_cast<double>(count);
    double total = 0.0;
    for (std::size_t b = 0; b < h.B; ++b) {
        const std::size_t len = lengths.empty() ? h.T : lengths[b];
        for (std::size_t t = 0; t < h.T; ++t) {
            const bool real = t < len;
            for (std::size_t k = 0; k < h.K; ++k) {
                const double d = h.at(t, b, k) - target.at(t, b, k);
                if (real) total += d * d;
                out.dh.at(t, b, k) = real ? 2.0 * d / denom : 0.0;
            }
        }
    }
    out.loss = total / denom;
    return out;
}
