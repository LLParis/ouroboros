#pragma once
#include <cstddef>
#include <vector>

struct AdamConfig {
    double lr = 1e-3;
    double beta1 = 0.9;
    double beta2 = 0.999;
    double eps = 1e-8;
    double weight_decay = 0.0;  // 0 switches the decay off
    bool decoupled = false;     // false: Adam with an L2 penalty; true: AdamW
    double clip_norm = 0.0;     // 0 switches the clipping off
};

// Adam and AdamW for one flat parameter vector.
//
// A call of step(theta, grad) does the following, in this order, where
// theta_old is the parameter vector as it was on entry:
//   1. Clip. Let norm be the 2-norm of grad taken over all entries together.
//      If clip_norm > 0 and norm > clip_norm, g = grad * (clip_norm / norm);
//      otherwise g = grad.
//   2. Coupled decay, only when decoupled is false:
//        g += weight_decay * theta_old
//      The decay term is added after the clipping and is never clipped itself.
//   3. t = t + 1, where t counts the calls of step and starts at 0. Then, for
//      every entry:
//        m = beta1 * m + (1 - beta1) * g
//        v = beta2 * v + (1 - beta2) * g * g
//        m_hat = m / (1 - beta1^t)
//        v_hat = v / (1 - beta2^t)
//   4. theta = theta_old - lr * m_hat / (sqrt(v_hat) + eps)
//   5. Decoupled decay, only when decoupled is true:
//        theta -= lr * weight_decay * theta_old
//      In this mode the decay never enters g, m or v.
class AdamOptimizer {
public:
    // Throws std::invalid_argument unless lr > 0, 0 <= beta1 < 1,
    // 0 <= beta2 < 1, eps > 0, weight_decay >= 0 and clip_norm >= 0.
    AdamOptimizer(std::size_t size, const AdamConfig& config);

    // Throws std::invalid_argument, changing nothing, if theta or grad does
    // not have exactly `size` entries.
    void step(std::vector<double>& theta, const std::vector<double>& grad);

    std::size_t steps() const { return t_; }
    const std::vector<double>& first_moment() const { return m_; }
    const std::vector<double>& second_moment() const { return v_; }

    // The 2-norm of the grad argument of the latest step, as passed in:
    // before clipping and without any decay term. 0 before the first step.
    double last_grad_norm() const { return last_norm_; }

private:
    AdamConfig cfg_;
    std::size_t t_ = 0;
    std::vector<double> m_, v_;
    double last_norm_ = 0.0;
};
