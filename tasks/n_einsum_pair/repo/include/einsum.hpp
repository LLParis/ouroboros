#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

// Dense row-major tensor. Rank 0 holds exactly one value.
struct Tensor {
    std::vector<std::size_t> shape;
    std::vector<double> data;

    explicit Tensor(std::vector<std::size_t> s) : shape(std::move(s)) {
        std::size_t total = 1;
        for (std::size_t d : shape) total *= d;
        data.assign(total, 0.0);
    }
    double& at(const std::vector<std::size_t>& index) {
        std::size_t pos = 0;
        for (std::size_t i = 0; i < shape.size(); ++i) pos = pos * shape[i] + index[i];
        return data[pos];
    }
    double at(const std::vector<std::size_t>& index) const { return const_cast<Tensor*>(this)->at(index); }
};

// Evaluates "<a labels>,<b labels>-><output labels>" with one letter per axis and
// no spaces, as numpy.einsum does in its explicit form. Any part may be empty.
//   - A label repeated within one tensor walks its diagonal: those axes share a
//     coordinate. That works for any rank and in either tensor.
//   - The output axes come in exactly the order written.
//   - Labels missing from the output are summed over.
//   - A zero-length axis is valid. A sum over no terms is 0, and the result has
//     the requested shape (which may itself be empty).
// Throws std::invalid_argument if:
//   - the spec lacks the comma or "->", or a label count differs from its rank;
//   - two axes with the same label differ in length, whether they are in the same
//     tensor or in different tensors;
//   - an output label is not in an input, or appears twice in the output.
Tensor einsum(const std::string& spec, const Tensor& a, const Tensor& b);
