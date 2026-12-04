#pragma once
#include <cstddef>
#include <vector>

// A discrete hidden Markov model with K states and M output symbols, in log
// space (logmath.hpp).
//   log_init[i]            log P(first state = i)
//   log_trans[i * K + j]   log P(next state = j | current state = i)
//                          (row = FROM state, column = TO state)
//   log_emit[i * M + o]    log P(symbol o | state i)
// An observation sequence is a vector of symbols o_0 .. o_(T-1); the state
// at time t emits o_t.
struct Hmm {
    std::size_t states = 0, symbols = 0;
    std::vector<double> log_init, log_trans, log_emit;
};

// Builds a model from plain probabilities (same layouts). Throws
// std::invalid_argument on wrong sizes or negative entries.
Hmm hmm_from_probabilities(std::size_t states, std::size_t symbols, const std::vector<double>& init,
                           const std::vector<double>& trans, const std::vector<double>& emit);

// Throws std::invalid_argument if the model's vectors do not match its
// sizes or a size is 0, and std::out_of_range if a symbol of obs is not
// below model.symbols.
void check_inputs(const Hmm& model, const std::vector<std::size_t>& obs);
