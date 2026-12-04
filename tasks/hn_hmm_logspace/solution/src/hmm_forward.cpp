#include "hmm_forward.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

#include "logmath.hpp"

std::vector<double> forward_log(const Hmm& model, const std::vector<std::size_t>& obs) {
    check_inputs(model, obs);
    const std::size_t K = model.states, M = model.symbols, T = obs.size();
    std::vector<double> alpha(T * K), terms(K);
    for (std::size_t t = 0; t < T; ++t) {
        for (std::size_t j = 0; j < K; ++j) {
            double reach = model.log_init[j];
            if (t > 0) {
                for (std::size_t i = 0; i < K; ++i) terms[i] = alpha[(t - 1) * K + i] + model.log_trans[i * K + j];
                reach = log_sum_exp(terms);
            }
            alpha[t * K + j] = reach + model.log_emit[j * M + obs[t]];
        }
    }
    return alpha;
}

std::vector<double> backward_log(const Hmm& model, const std::vector<std::size_t>& obs) {
    check_inputs(model, obs);
    const std::size_t K = model.states, M = model.symbols, T = obs.size();
    std::vector<double> beta(T * K, 0.0), terms(K);
    for (std::size_t t = T; t-- > 0;) {
        if (t + 1 == T) continue;
        for (std::size_t i = 0; i < K; ++i) {
            for (std::size_t j = 0; j < K; ++j) {
                terms[j] = model.log_trans[i * K + j] + model.log_emit[j * M + obs[t + 1]] + beta[(t + 1) * K + j];
            }
            beta[t * K + i] = log_sum_exp(terms);
        }
    }
    return beta;
}

double log_likelihood(const Hmm& model, const std::vector<std::size_t>& obs) {
    const std::vector<double> alpha = forward_log(model, obs);
    if (obs.empty()) return 0.0;
    return log_sum_exp(&alpha[(obs.size() - 1) * model.states], model.states);
}

std::vector<double> posteriors(const Hmm& model, const std::vector<std::size_t>& obs) {
    const std::vector<double> alpha = forward_log(model, obs), beta = backward_log(model, obs);
    const double total = log_likelihood(model, obs);
    if (total == -std::numeric_limits<double>::infinity()) throw std::domain_error("hmm: sequence has probability 0");
    std::vector<double> gamma(alpha.size());
    for (std::size_t k = 0; k < gamma.size(); ++k) gamma[k] = std::exp(alpha[k] + beta[k] - total);
    return gamma;
}

std::vector<double> expected_transitions(const Hmm& model, const std::vector<std::size_t>& obs) {
    const std::vector<double> alpha = forward_log(model, obs), beta = backward_log(model, obs);
    const std::size_t K = model.states, M = model.symbols, T = obs.size();
    const double total = log_likelihood(model, obs);
    if (total == -std::numeric_limits<double>::infinity()) throw std::domain_error("hmm: sequence has probability 0");
    std::vector<double> counts(K * K, 0.0);
    for (std::size_t t = 0; t + 1 < T; ++t) {
        for (std::size_t i = 0; i < K; ++i) {
            for (std::size_t j = 0; j < K; ++j) {
                const double joint = alpha[t * K + i] + model.log_trans[i * K + j] + model.log_emit[j * M + obs[t + 1]] +
                                     beta[(t + 1) * K + j];
                counts[i * K + j] += std::exp(joint - total);
            }
        }
    }
    return counts;
}
