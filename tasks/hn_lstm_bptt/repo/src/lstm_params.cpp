#include "lstm_params.hpp"

#include <algorithm>
#include <stdexcept>

LstmParams::LstmParams(std::size_t input_features, std::size_t hidden_features)
    : input(input_features),
      hidden(hidden_features),
      w(4 * hidden_features, input_features + hidden_features),
      dw(4 * hidden_features, input_features + hidden_features),
      b(4 * hidden_features, 0.0),
      db(4 * hidden_features, 0.0) {
    if (input == 0 || hidden == 0) throw std::invalid_argument("lstm: sizes must be positive");
}

void LstmParams::zero_grad() {
    std::fill(dw.v.begin(), dw.v.end(), 0.0);
    std::fill(db.begin(), db.end(), 0.0);
}
