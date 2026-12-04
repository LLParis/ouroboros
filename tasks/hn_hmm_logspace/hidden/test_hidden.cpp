#include <limits>
#include <stdexcept>

#include "hmm_forward.hpp"
#include "hmm_viterbi.hpp"
#include "logmath.hpp"
#include "mini_test.hpp"

using Obs = std::vector<std::size_t>;

static const double kNegInf = -std::numeric_limits<double>::infinity();

static Hmm three_state() {
    return hmm_from_probabilities(3, 3, {0.5, 0.2, 0.3}, {0.6, 0.3, 0.1, 0.1, 0.7, 0.2, 0.25, 0.25, 0.5},
                                  {0.7, 0.2, 0.1, 0.1, 0.6, 0.3, 0.3, 0.3, 0.4});
}

// Left to right: state i can only stay or move to i + 1; starts in state 0.
static Hmm left_to_right() {
    return hmm_from_probabilities(3, 2, {1.0, 0.0, 0.0}, {0.5, 0.5, 0.0, 0.0, 0.5, 0.5, 0.0, 0.0, 1.0},
                                  {0.9, 0.1, 0.2, 0.8, 1.0, 0.0});
}

// Every state sequence with its joint probability, by plain enumeration.
struct Enumeration {
    double total = 0.0, best = 0.0;
    std::vector<double> gamma, xi;
    Enumeration(const Hmm& m, const std::vector<std::size_t>& obs) {
        const std::size_t K = m.states, T = obs.size();
        gamma.assign(T * K, 0.0);
        xi.assign(K * K, 0.0);
        std::size_t paths = 1;
        for (std::size_t t = 0; t < T; ++t) paths *= K;
        std::vector<std::size_t> s(T);
        for (std::size_t code = 0; code < paths; ++code) {
            std::size_t rest = code;
            double p = 1.0;
            for (std::size_t t = 0; t < T; ++t) {
                s[t] = rest % K;
                rest /= K;
                p *= std::exp(t == 0 ? m.log_init[s[t]] : m.log_trans[s[t - 1] * K + s[t]]) *
                     std::exp(m.log_emit[s[t] * m.symbols + obs[t]]);
            }
            total += p;
            best = std::fmax(best, p);
            for (std::size_t t = 0; t < T; ++t) gamma[t * K + s[t]] += p;
            for (std::size_t t = 0; t + 1 < T; ++t) xi[s[t] * K + s[t + 1]] += p;
        }
        for (double& g : gamma) g /= total;
        for (double& x : xi) x /= total;
    }
};

static double path_log_prob(const Hmm& m, const std::vector<std::size_t>& obs, const std::vector<std::size_t>& s) {
    double lp = 0.0;
    for (std::size_t t = 0; t < obs.size(); ++t) {
        lp += (t == 0 ? m.log_init[s[t]] : m.log_trans[s[t - 1] * m.states + s[t]]) + m.log_emit[s[t] * m.symbols + obs[t]];
    }
    return lp;
}

static std::vector<std::size_t> pattern(std::size_t n, std::size_t symbols) {
    std::vector<std::size_t> obs(n);
    for (std::size_t t = 0; t < n; ++t) obs[t] = (t * t + 3 * t / 2) % symbols;
    return obs;
}

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(log_sum_exp_of_extreme_values) {
    CHECK_NEAR(log_sum_exp({-1000.0, -1000.0}), -1000.0 + std::log(2.0), 1e-9);
    CHECK_NEAR(log_sum_exp({1000.0, 999.0}), 1000.0 + std::log1p(std::exp(-1.0)), 1e-9);
    CHECK_NEAR(log_sum_exp({-5000.0, 3.0, kNegInf}), 3.0, 1e-12);
    CHECK_NEAR(log_sum_exp({kNegInf, -800.0}), -800.0, 1e-12);
    std::vector<double> many(1000, -745.0);
    CHECK_NEAR(log_sum_exp(many), -745.0 + std::log(1000.0), 1e-9);
}

TEST(log_sum_exp_of_impossible_terms) {
    CHECK_EQ(log_sum_exp({kNegInf, kNegInf, kNegInf}), kNegInf);
    CHECK_EQ(log_sum_exp({kNegInf}), kNegInf);
    CHECK_EQ(log_sum_exp(std::vector<double>{}), kNegInf);
}

TEST(long_sequence_likelihood_matches_scaled_recursion) {
    const Hmm m = three_state();
    const std::vector<std::size_t> obs = pattern(3000, 3);
    // Probability-space forward pass, renormalized at every step.
    std::vector<double> a(3), next(3);
    double log_total = 0.0;
    for (std::size_t t = 0; t < obs.size(); ++t) {
        double norm = 0.0;
        for (std::size_t j = 0; j < 3; ++j) {
            double reach = 0.0;
            if (t == 0) {
                reach = std::exp(m.log_init[j]);
            } else {
                for (std::size_t i = 0; i < 3; ++i) reach += a[i] * std::exp(m.log_trans[i * 3 + j]);
            }
            next[j] = reach * std::exp(m.log_emit[j * 3 + obs[t]]);
            norm += next[j];
        }
        for (std::size_t j = 0; j < 3; ++j) a[j] = next[j] / norm;
        log_total += std::log(norm);
    }
    const double got = log_likelihood(m, obs);
    CHECK(std::isfinite(got));
    CHECK(got < -2000.0);
    CHECK_NEAR(got, log_total, 1e-7);
    const std::vector<double> gamma = posteriors(m, obs);
    for (std::size_t t = 0; t < obs.size(); t += 97) CHECK_NEAR(gamma[3 * t] + gamma[3 * t + 1] + gamma[3 * t + 2], 1.0, 1e-9);
}

TEST(forbidden_transitions_stay_exact_zeros) {
    const Hmm m = left_to_right();
    const std::vector<std::size_t> obs{0, 0, 1, 1, 0};
    const Enumeration want(m, obs);
    const std::vector<double> alpha = forward_log(m, obs), beta = backward_log(m, obs);
    for (double a : alpha) CHECK(!std::isnan(a));
    for (double b : beta) CHECK(!std::isnan(b));
    CHECK_EQ(alpha[1], kNegInf);
    CHECK_EQ(alpha[2], kNegInf);
    CHECK_NEAR(std::exp(log_likelihood(m, obs)), want.total, 1e-12);
    const std::vector<double> gamma = posteriors(m, obs);
    for (std::size_t k = 0; k < gamma.size(); ++k) CHECK_NEAR(gamma[k], want.gamma[k], 1e-12);
    const std::vector<double> xi = expected_transitions(m, obs);
    for (std::size_t k = 0; k < 9; ++k) CHECK_NEAR(xi[k], want.xi[k], 1e-12);
    CHECK_EQ(xi[2], 0.0);
    CHECK_EQ(xi[3], 0.0);
}

TEST(lattices_match_their_definitions) {
    const Hmm m = three_state();
    const std::vector<std::size_t> obs{2, 0, 1, 1, 2};
    const std::vector<double> alpha = forward_log(m, obs), beta = backward_log(m, obs);
    for (std::size_t t = 0; t < 5; ++t) {
        const std::vector<std::size_t> head(obs.begin(), obs.begin() + t + 1), tail(obs.begin() + t + 1, obs.end());
        const Enumeration prefix(m, head);
        for (std::size_t i = 0; i < 3; ++i) {
            CHECK_NEAR(std::exp(alpha[t * 3 + i]), prefix.gamma[t * 3 + i] * prefix.total, 1e-12);
            // P(tail | state i at t): a model that starts where state i's row of the transition table points.
            Hmm from_i = m;
            for (std::size_t j = 0; j < 3; ++j) from_i.log_init[j] = m.log_trans[i * 3 + j];
            const double want = tail.empty() ? 1.0 : Enumeration(from_i, tail).total;
            CHECK_NEAR(std::exp(beta[t * 3 + i]), want, 1e-12);
        }
    }
}

TEST(posteriors_match_enumeration) {
    const Hmm m = three_state();
    for (const Obs& obs : {Obs{1}, Obs{2, 0, 1, 1, 2}, Obs{0, 0, 0, 2, 1, 2, 0}}) {
        const Enumeration want(m, obs);
        const std::vector<double> gamma = posteriors(m, obs);
        CHECK_EQ(gamma.size(), want.gamma.size());
        for (std::size_t k = 0; k < gamma.size(); ++k) CHECK_NEAR(gamma[k], want.gamma[k], 1e-12);
    }
}

TEST(expected_transitions_match_enumeration) {
    const Hmm m = three_state();
    for (const Obs& obs : {Obs{1, 2}, Obs{2, 0, 1, 1, 2}, Obs{0, 0, 0, 2, 1, 2, 0}}) {
        const Enumeration want(m, obs);
        const std::vector<double> xi = expected_transitions(m, obs);
        double sum = 0.0;
        for (std::size_t k = 0; k < 9; ++k) {
            CHECK_NEAR(xi[k], want.xi[k], 1e-12);
            sum += xi[k];
        }
        CHECK_NEAR(sum, double(obs.size() - 1), 1e-11);
    }
    for (double x : expected_transitions(m, {1})) CHECK_EQ(x, 0.0);
    for (double x : expected_transitions(m, {})) CHECK_EQ(x, 0.0);
}

TEST(viterbi_matches_enumeration) {
    const Hmm m = three_state();
    for (const Obs& obs : {Obs{1}, Obs{2, 0, 1, 1, 2, 0}, Obs{0, 0, 0, 2, 1, 2, 0, 1}}) {
        const Enumeration want(m, obs);
        const StatePath path = viterbi(m, obs);
        CHECK_EQ(path.states.size(), obs.size());
        CHECK_NEAR(std::exp(path.log_prob), want.best, 1e-13);
        CHECK_NEAR(path_log_prob(m, obs, path.states), path.log_prob, 1e-10);
    }
}

TEST(viterbi_ties_follow_the_stated_rule) {
    // Fully symmetric: every state sequence is equally probable.
    const Hmm flat = hmm_from_probabilities(3, 2, {1.0 / 3, 1.0 / 3, 1.0 / 3}, std::vector<double>(9, 1.0 / 3),
                                            std::vector<double>(6, 0.5));
    const StatePath all = viterbi(flat, {0, 1, 1, 0});
    for (std::size_t s : all.states) CHECK_EQ(s, std::size_t(0));
    // States 1 and 2 are twins; state 0 cannot emit symbol 1.
    const Hmm twins = hmm_from_probabilities(3, 2, {0.2, 0.4, 0.4}, {0.5, 0.25, 0.25, 0.5, 0.25, 0.25, 0.5, 0.25, 0.25},
                                             {1.0, 0.0, 0.25, 0.75, 0.25, 0.75});
    const StatePath p = viterbi(twins, {1, 1, 0, 1});
    CHECK_EQ(p.states[0], std::size_t(1));
    CHECK_EQ(p.states[1], std::size_t(1));
    CHECK_EQ(p.states[2], std::size_t(0));
    CHECK_EQ(p.states[3], std::size_t(1));
}

TEST(viterbi_on_a_long_sequence) {
    const Hmm m = three_state();
    const std::vector<std::size_t> obs = pattern(4000, 3);
    const StatePath path = viterbi(m, obs);
    CHECK(std::isfinite(path.log_prob));
    CHECK(path.log_prob < -2000.0);
    CHECK_NEAR(path_log_prob(m, obs, path.states), path.log_prob, 1e-6);
    CHECK(path.log_prob <= log_likelihood(m, obs));
    const Hmm chain = left_to_right();
    const StatePath forced = viterbi(chain, {0, 1, 0, 0});
    CHECK_EQ(forced.states[0], std::size_t(0));
    CHECK_EQ(forced.states[1], std::size_t(1));
    CHECK_EQ(forced.states[2], std::size_t(2));
    CHECK_EQ(forced.states[3], std::size_t(2));
    CHECK_NEAR(std::exp(forced.log_prob), 0.9 * 0.5 * 0.8 * 0.5 * 1.0 * 1.0 * 1.0, 1e-12);
}

TEST(impossible_sequences_are_domain_errors) {
    const Hmm m = left_to_right();
    // Neither state of this model can emit symbol 1.
    const Hmm strict = hmm_from_probabilities(2, 2, {1.0, 0.0}, {0.0, 1.0, 0.0, 1.0}, {1.0, 0.0, 1.0, 0.0});
    const std::vector<std::size_t> bad{0, 1};
    CHECK_EQ(log_likelihood(strict, bad), kNegInf);
    int n = 0;
    n += throws<std::domain_error>([&] { viterbi(strict, bad); });
    n += throws<std::domain_error>([&] { posteriors(strict, bad); });
    n += throws<std::domain_error>([&] { expected_transitions(strict, bad); });
    CHECK_EQ(n, 3);
    const StatePath ok = viterbi(strict, {0, 0, 0});
    CHECK_EQ(ok.states[0], std::size_t(0));
    CHECK_EQ(ok.states[2], std::size_t(1));
    CHECK_NEAR(ok.log_prob, 0.0, 1e-12);
    CHECK(std::isfinite(log_likelihood(m, {0, 1, 0})));
}

TEST(empty_sequence_conventions) {
    const Hmm m = three_state();
    CHECK_EQ(log_likelihood(m, {}), 0.0);
    CHECK(forward_log(m, {}).empty());
    CHECK(backward_log(m, {}).empty());
    CHECK(posteriors(m, {}).empty());
    const StatePath path = viterbi(m, {});
    CHECK(path.states.empty());
    CHECK_EQ(path.log_prob, 0.0);
    const std::vector<double> beta = backward_log(m, {2});
    CHECK_EQ(beta.size(), std::size_t(3));
    for (double b : beta) CHECK_EQ(b, 0.0);
}

TEST(rejects_bad_symbols_and_models) {
    const Hmm m = three_state();
    int n = 0;
    n += throws<std::out_of_range>([&] { forward_log(m, {0, 3}); });
    n += throws<std::out_of_range>([&] { backward_log(m, {3}); });
    n += throws<std::out_of_range>([&] { viterbi(m, {1, 7}); });
    n += throws<std::out_of_range>([&] { log_likelihood(m, {5}); });
    Hmm broken = m;
    broken.log_trans.pop_back();
    n += throws<std::invalid_argument>([&] { forward_log(broken, {0}); });
    n += throws<std::invalid_argument>([&] { viterbi(broken, {0}); });
    n += throws<std::invalid_argument>([] { hmm_from_probabilities(2, 2, {0.5, 0.5}, {1.0, 0.0, 0.0}, {0.5, 0.5, 0.5, 0.5}); });
    CHECK_EQ(n, 7);
}

TEST_MAIN
