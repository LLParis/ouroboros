#include "hmm_model.hpp"

#include <cmath>
#include <stdexcept>

namespace {

std::vector<double> logs(const std::vector<double>& p) {
    std::vector<double> out(p.size());
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (!(p[i] >= 0.0)) throw std::invalid_argument("hmm: probabilities must not be negative");
        out[i] = std::log(p[i]);
    }
    return out;
}

}  // namespace

Hmm hmm_from_probabilities(std::size_t states, std::size_t symbols, const std::vector<double>& init,
                           const std::vector<double>& trans, const std::vector<double>& emit) {
    Hmm model;
    model.states = states;
    model.symbols = symbols;
    model.log_init = logs(init);
    model.log_trans = logs(trans);
    model.log_emit = logs(emit);
    check_inputs(model, {});
    return model;
}

void check_inputs(const Hmm& model, const std::vector<std::size_t>& obs) {
    const std::size_t K = model.states, M = model.symbols;
    if (K == 0 || M == 0 || model.log_init.size() != K || model.log_trans.size() != K * K ||
        model.log_emit.size() != K * M) {
        throw std::invalid_argument("hmm: inconsistent model");
    }
    for (std::size_t o : obs) {
        if (o >= M) throw std::out_of_range("hmm: symbol out of range");
    }
}
