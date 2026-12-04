#pragma once
#include <cstddef>
#include <vector>

// Conventions shared by the whole library
// ---------------------------------------
// * A Seq holds one value per (time step, batch element, feature):
//   entry (t, b, k) is v[(t * B + b) * K + k]. T counts time steps.
// * A Grid is a plain row-major matrix; for states it is batch x hidden.
// * Batch elements never influence each other.
// * `lengths` gives the number of real steps of each batch element. It is
//   either empty, which means every element has all T steps, or has exactly
//   B entries, each between 0 and T. Steps t >= lengths[b] are padding.
// * Backward functions take the gradient of a scalar loss with respect to
//   their outputs and produce the exact gradient with respect to their
//   inputs. Parameter gradients are ADDED to the dw and db buffers and stay
//   until zero_grad().
// * Invalid shapes throw std::invalid_argument.
struct Seq {
    std::size_t T = 0, B = 0, K = 0;
    std::vector<double> v;
    Seq() = default;
    Seq(std::size_t steps, std::size_t batch, std::size_t features)
        : T(steps), B(batch), K(features), v(steps * batch * features, 0.0) {}
    std::size_t flat(std::size_t t, std::size_t b, std::size_t k) const { return (t * B + b) * K + k; }
    double& at(std::size_t t, std::size_t b, std::size_t k) { return v[flat(t, b, k)]; }
    double at(std::size_t t, std::size_t b, std::size_t k) const { return v[flat(t, b, k)]; }
    bool same_shape(const Seq& o) const { return T == o.T && B == o.B && K == o.K; }
};

struct Grid {
    std::size_t rows = 0, cols = 0;
    std::vector<double> v;
    Grid() = default;
    Grid(std::size_t r, std::size_t c) : rows(r), cols(c), v(r * c, 0.0) {}
    double& operator()(std::size_t r, std::size_t c) { return v[r * cols + c]; }
    double operator()(std::size_t r, std::size_t c) const { return v[r * cols + c]; }
};
