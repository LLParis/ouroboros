#pragma once
#include <vector>

#include "lstm_cell.hpp"
#include "seq_tensor.hpp"

struct SeqCache {
    std::size_t T = 0, B = 0;
    std::vector<CellCache> steps;  // (t * B + b)
    std::vector<char> real;        // (t * B + b): 1 if the step was a real step
};

// Runs the layer over x (T x B x input). Batch element b starts from row b of
// h0 and c0 (each B x hidden). On a real step the state advances by
// cell_forward; on a padding step (see seq_tensor.hpp) the state (h and c)
// is carried over unchanged. The result is T x B x hidden and entry (t, b, .)
// is the h state of element b after step t, so on padding steps it repeats
// the last real output, or h0 if the element has no real step at all.
// Throws std::invalid_argument for wrong feature counts, wrong h0/c0 shapes
// or bad lengths.
Seq lstm_forward(const LstmParams& p, const Seq& x, const std::vector<std::size_t>& lengths, const Grid& h0,
                 const Grid& c0, SeqCache& cache);

struct SeqGrads {
    Seq dx;        // T x B x input; zero on padding steps
    Grid dh0, dc0; // B x hidden
};

// Backward pass through time for the forward call that filled `cache`.
// dout is the loss gradient with respect to every entry of the forward
// result, entries on padding steps included.
// Returns the exact gradients with respect to x, h0 and c0 and adds the
// parameter gradients to p.dw and p.db.
// Throws std::invalid_argument if dout is not T x B x hidden.
SeqGrads lstm_backward(LstmParams& p, const SeqCache& cache, const Seq& dout);
