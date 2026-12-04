#pragma once
#include <vector>

#include "hmm_model.hpp"

// All functions validate with check_inputs (hmm_model.hpp). T is obs.size().
// A lattice is a T x K table, row-major: entry (t, i) is at [t * K + i].

// alpha(t, i) = log P(o_0 .. o_t, state at t = i). Empty for T == 0.
std::vector<double> forward_log(const Hmm& model, const std::vector<std::size_t>& obs);

// beta(t, i) = log P(o_(t+1) .. o_(T-1) | state at t = i), so the last row
// is all 0 (an empty product). Empty for T == 0.
std::vector<double> backward_log(const Hmm& model, const std::vector<std::size_t>& obs);

// log P(o_0 .. o_(T-1)). The empty sequence has probability 1.
double log_likelihood(const Hmm& model, const std::vector<std::size_t>& obs);

// gamma(t, i) = P(state at t = i | whole sequence), as plain probabilities;
// every row sums to 1. Throws std::domain_error if the sequence has
// probability 0 under the model.
std::vector<double> posteriors(const Hmm& model, const std::vector<std::size_t>& obs);

// The K x K table (row = from, column = to) of expected transition counts:
// entry (i, j) = sum over t = 0 .. T - 2 of
//   P(state at t = i and state at t + 1 = j | whole sequence).
// All zeros when T < 2. Throws std::domain_error if the sequence has
// probability 0.
std::vector<double> expected_transitions(const Hmm& model, const std::vector<std::size_t>& obs);
