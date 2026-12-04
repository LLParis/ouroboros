#include "hmm_viterbi.hpp"

#include <limits>
#include <stdexcept>

StatePath viterbi(const Hmm& model, const std::vector<std::size_t>& obs) {
    check_inputs(model, obs);
    const std::size_t K = model.states, M = model.symbols, T = obs.size();
    const double ninf = -std::numeric_limits<double>::infinity();
    StatePath path;
    if (T == 0) return path;
    std::vector<double> score(T * K, ninf);
    std::vector<std::size_t> from(T * K, 0);
    for (std::size_t j = 0; j < K; ++j) score[j] = model.log_init[j] + model.log_emit[j * M + obs[0]];
    for (std::size_t t = 1; t < T; ++t) {
        for (std::size_t j = 0; j < K; ++j) {
            double best = ninf;
            std::size_t arg = 0;
            for (std::size_t i = 0; i < K; ++i) {
                const double candidate = score[(t - 1) * K + i] + model.log_trans[i * K + j];
                if (candidate > best) {
                    best = candidate;
                    arg = i;
                }
            }
            score[t * K + j] = best + model.log_emit[j * M + obs[t]];
            from[t * K + j] = arg;
        }
    }
    double best = ninf;
    std::size_t last = 0;
    for (std::size_t j = 0; j < K; ++j) {
        if (score[(T - 1) * K + j] > best) {
            best = score[(T - 1) * K + j];
            last = j;
        }
    }
    if (best == ninf) throw std::domain_error("hmm: no state sequence has positive probability");
    path.log_prob = best;
    path.states.assign(T, last);
    for (std::size_t t = T - 1; t > 0; --t) path.states[t - 1] = from[t * K + path.states[t]];
    return path;
}
