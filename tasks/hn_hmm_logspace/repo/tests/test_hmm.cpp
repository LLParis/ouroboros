#include "hmm_forward.hpp"
#include "hmm_viterbi.hpp"
#include "logmath.hpp"
#include "mini_test.hpp"

using Obs = std::vector<std::size_t>;

// Two states, two symbols; state 0 mostly emits symbol 0 and tends to stay.
static Hmm weather() {
    return hmm_from_probabilities(2, 2, {0.6, 0.4}, {0.7, 0.3, 0.2, 0.8}, {0.9, 0.1, 0.3, 0.7});
}

// P(obs) by summing over every state sequence.
static double brute_likelihood(const Hmm& m, const std::vector<std::size_t>& obs) {
    const std::size_t K = m.states, T = obs.size();
    std::size_t paths = 1;
    for (std::size_t t = 0; t < T; ++t) paths *= K;
    double total = 0.0;
    for (std::size_t code = 0; code < paths; ++code) {
        std::size_t rest = code, prev = 0;
        double lp = 0.0;
        for (std::size_t t = 0; t < T; ++t) {
            const std::size_t s = rest % K;
            rest /= K;
            lp += (t == 0 ? m.log_init[s] : m.log_trans[prev * K + s]) + m.log_emit[s * m.symbols + obs[t]];
            prev = s;
        }
        total += std::exp(lp);
    }
    return total;
}

TEST(log_sum_exp_of_small_values) {
    CHECK_NEAR(log_sum_exp({0.0, 0.0}), std::log(2.0), 1e-12);
    CHECK_NEAR(log_sum_exp({std::log(0.25), std::log(0.5), std::log(0.125)}), std::log(0.875), 1e-12);
    CHECK_NEAR(log_sum_exp({-3.5}), -3.5, 1e-12);
}

TEST(forward_two_steps_by_hand) {
    const std::vector<double> alpha = forward_log(weather(), {0, 1});
    CHECK_NEAR(std::exp(alpha[0]), 0.54, 1e-12);
    CHECK_NEAR(std::exp(alpha[1]), 0.12, 1e-12);
    CHECK_NEAR(std::exp(alpha[2]), (0.54 * 0.7 + 0.12 * 0.2) * 0.1, 1e-12);
    CHECK_NEAR(std::exp(alpha[3]), (0.54 * 0.3 + 0.12 * 0.8) * 0.7, 1e-12);
}

TEST(likelihood_matches_enumeration) {
    const Hmm m = weather();
    for (const Obs& obs : {Obs{0}, Obs{1, 1, 0}, Obs{0, 1, 0, 0, 1}}) {
        CHECK_NEAR(std::exp(log_likelihood(m, obs)), brute_likelihood(m, obs), 1e-12);
    }
}

TEST(backward_two_steps_by_hand) {
    const std::vector<double> beta = backward_log(weather(), {0, 1, 0});
    CHECK_NEAR(beta[4], 0.0, 1e-12);
    CHECK_NEAR(beta[5], 0.0, 1e-12);
    CHECK_NEAR(std::exp(beta[2]), 0.7 * 0.9 + 0.3 * 0.3, 1e-12);
    CHECK_NEAR(std::exp(beta[3]), 0.2 * 0.9 + 0.8 * 0.3, 1e-12);
    CHECK_NEAR(std::exp(beta[0]), 0.7 * 0.1 * 0.72 + 0.3 * 0.7 * 0.42, 1e-12);
}

TEST(forward_and_backward_agree_at_every_step) {
    const Hmm m = weather();
    const std::vector<std::size_t> obs{1, 0, 0, 1, 1, 0};
    const std::vector<double> alpha = forward_log(m, obs), beta = backward_log(m, obs);
    const double total = log_likelihood(m, obs);
    for (std::size_t t = 0; t < obs.size(); ++t) {
        CHECK_NEAR(log_sum_exp({alpha[2 * t] + beta[2 * t], alpha[2 * t + 1] + beta[2 * t + 1]}), total, 1e-11);
    }
}

TEST(posteriors_are_distributions) {
    const Hmm m = weather();
    const std::vector<std::size_t> obs{0, 0, 1};
    const std::vector<double> gamma = posteriors(m, obs);
    for (std::size_t t = 0; t < 3; ++t) CHECK_NEAR(gamma[2 * t] + gamma[2 * t + 1], 1.0, 1e-12);
    const double p = brute_likelihood(m, obs);
    // State 0 at the last step: sum of the four paths that end in state 0.
    const double end0 = 0.1 * (0.6 * 0.9 * (0.7 * 0.9 * 0.7 + 0.3 * 0.3 * 0.2) + 0.4 * 0.3 * (0.2 * 0.9 * 0.7 + 0.8 * 0.3 * 0.2));
    CHECK_NEAR(gamma[4], end0 / p, 1e-12);
}

TEST(viterbi_follows_the_evidence) {
    const StatePath path = viterbi(weather(), {1, 1, 0, 0});
    CHECK_EQ(path.states.size(), std::size_t(4));
    CHECK_EQ(path.states[0], std::size_t(1));
    CHECK_EQ(path.states[1], std::size_t(1));
    CHECK_EQ(path.states[2], std::size_t(0));
    CHECK_EQ(path.states[3], std::size_t(0));
}

TEST(viterbi_reports_the_path_probability) {
    const StatePath path = viterbi(weather(), {1, 1, 0, 0});
    CHECK_NEAR(std::exp(path.log_prob), 0.4 * 0.7 * 0.8 * 0.7 * 0.2 * 0.9 * 0.7 * 0.9, 1e-12);
}

TEST_MAIN
