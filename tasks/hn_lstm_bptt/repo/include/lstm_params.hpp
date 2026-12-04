#pragma once
#include <vector>

#include "seq_tensor.hpp"

// Parameters of one LSTM layer with `input` input features and `hidden`
// state features.
//
// Layout. w has 4 * hidden rows and input + hidden columns. A row acts on
// the concatenation [x, h_prev]: columns 0 .. input - 1 multiply x and
// columns input .. input + hidden - 1 multiply h_prev. The rows come in four
// blocks of `hidden` rows each, in this order:
//   block 0: input gate i     block 1: forget gate f
//   block 2: candidate g      block 3: output gate o
// b has one entry per row of w, in the same order.
struct LstmParams {
    std::size_t input, hidden;
    Grid w, dw;
    std::vector<double> b, db;

    // Everything starts at zero. Throws std::invalid_argument if a size is 0.
    LstmParams(std::size_t input_features, std::size_t hidden_features);

    void zero_grad();
};
