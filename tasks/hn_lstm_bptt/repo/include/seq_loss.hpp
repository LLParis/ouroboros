#pragma once
#include <vector>

#include "seq_tensor.hpp"

struct SeqLoss {
    double loss = 0.0;
    Seq dh;  // gradient of loss with respect to every entry of h
};

// Mean squared error between h and target over the REAL entries only:
// an entry (t, b, k) is real when t < lengths[b] (seq_tensor.hpp).
//   loss = (sum over real entries of (h - target)^2) / (number of real entries)
// Padding entries contribute neither to the sum nor to the count, and the
// loss does not depend on them. If there is no real entry at all the loss is
// 0. dh is the exact gradient of the loss.
// Throws std::invalid_argument if the shapes differ or lengths is bad.
SeqLoss masked_mse(const Seq& h, const Seq& target, const std::vector<std::size_t>& lengths);
