#include "loss.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

LossResult smoothed_cross_entropy(const std::vector<double>& logits, std::size_t batch, std::size_t classes,
                                  const std::vector<std::size_t>& labels, double smoothing) {
    if (batch == 0 || classes == 0) throw std::invalid_argument("loss: empty batch or no classes");
    if (logits.size() != batch * classes || labels.size() != batch) throw std::invalid_argument("loss: size mismatch");
    if (!(smoothing >= 0.0 && smoothing < 1.0)) throw std::invalid_argument("loss: smoothing must be in [0, 1)");
    LossResult out;
    out.dlogits.assign(logits.size(), 0.0);
    double total = 0.0;
    for (std::size_t r = 0; r < batch; ++r) {
        if (labels[r] >= classes) throw std::out_of_range("loss: label out of range");
        const double* row = &logits[r * classes];
        const double top = *std::max_element(row, row + classes);
        double acc = 0.0;
        for (std::size_t c = 0; c < classes; ++c) acc += std::exp(row[c] - top);
        const double lse = top + std::log(acc);
        for (std::size_t c = 0; c < classes; ++c) {
            const double logp = row[c] - lse;
            const double prob = std::exp(row[c]) / std::exp(lse);
            const double target = smoothing / static_cast<double>(classes) + (c == labels[r] ? 1.0 - smoothing : 0.0);
            total -= target * logp;
            const double grad = prob - (c == labels[r] ? 1.0 : 0.0);
            out.dlogits[r * classes + c] = grad;
        }
    }
    out.loss = total / static_cast<double>(batch);
    return out;
}
