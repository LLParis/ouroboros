#pragma once
#include <cstddef>
#include <vector>

struct LossResult {
    double loss = 0.0;
    std::vector<double> dlogits;  // batch x classes, row-major
};

// Cross entropy with label smoothing for a batch of logits (batch x classes,
// row-major). For one row with label y and K classes the target distribution
// is  t(c) = smoothing / K + (c == y ? 1 - smoothing : 0)  and the row's loss
// is  -sum over c of t(c) * log softmax(z)(c).
// `loss` is the MEAN of the row losses over the batch, and dlogits is the
// exact gradient of that mean with respect to every logit.
// Both must be finite and accurate for any finite logits, including logits
// in the thousands, positive or negative.
// Throws std::invalid_argument if batch or classes is 0, if logits or labels
// has the wrong length, or unless 0 <= smoothing < 1; std::out_of_range if a
// label is not below classes.
LossResult smoothed_cross_entropy(const std::vector<double>& logits, std::size_t batch, std::size_t classes,
                                  const std::vector<std::size_t>& labels, double smoothing);
