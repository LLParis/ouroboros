#pragma once
#include <vector>

#include "lstm_params.hpp"

// What one step has to remember for its backward pass.
struct CellCache {
    std::vector<double> x, h_prev, c_prev, i, f, g, o, c, tanh_c;
};

// One LSTM step for one batch element. With a = w [x, h_prev] + b split into
// the four blocks of lstm_params.hpp:
//   i = sigmoid(a_i)   f = sigmoid(a_f)   g = tanh(a_g)   o = sigmoid(a_o)
//   c = f * c_prev + i * g          (elementwise)
//   h = o * tanh(c)
// x points at `input` values; h_prev and c_prev have `hidden` entries.
void cell_forward(const LstmParams& p, const double* x, const std::vector<double>& h_prev,
                  const std::vector<double>& c_prev, std::vector<double>& h, std::vector<double>& c, CellCache& cache);

// Backward pass of the step that filled `cache`. The step is a function
// (x, h_prev, c_prev, parameters) -> (h, c); dh and dc are the loss gradients
// with respect to those two outputs. Produces the exact gradients with
// respect to x, h_prev and c_prev and adds the parameter gradients to p.dw
// and p.db.
void cell_backward(LstmParams& p, const CellCache& cache, const std::vector<double>& dh, const std::vector<double>& dc,
                   std::vector<double>& dx, std::vector<double>& dh_prev, std::vector<double>& dc_prev);
