#pragma once
#include <vector>

#include "hmm_model.hpp"

struct StatePath {
    std::vector<std::size_t> states;  // one state per observation
    double log_prob = 0.0;            // log P(states and observations)
};

// The most probable state sequence for obs and its joint log probability.
// When several sequences are equally probable the result is fixed by this
// rule: the last state is the lowest-numbered state at which a best
// sequence can end; then, going backwards one step at a time, the state at
// t - 1 is the lowest-numbered state from which a best sequence can reach
// the state already chosen for t.
// The empty sequence gives an empty path with log_prob 0.
// Validates with check_inputs. Throws std::domain_error if no state sequence
// has positive probability.
StatePath viterbi(const Hmm& model, const std::vector<std::size_t>& obs);
