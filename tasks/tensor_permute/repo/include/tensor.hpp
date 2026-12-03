#pragma once
#include <cstddef>
#include <vector>

// Dense row-major tensor of doubles.
class Tensor {
public:
    explicit Tensor(std::vector<std::size_t> shape);

    const std::vector<std::size_t>& shape() const { return shape_; }
    std::size_t rank() const { return shape_.size(); }
    std::size_t size() const { return data_.size(); }

    // Throws std::out_of_range if index has the wrong rank or any coordinate
    // is past the end of its axis.
    double& at(const std::vector<std::size_t>& index);
    double at(const std::vector<std::size_t>& index) const;

    // Returns a tensor whose axis i is this tensor's axis axes[i].
    // Throws std::invalid_argument unless axes is a permutation of 0..rank-1.
    Tensor permute(const std::vector<std::size_t>& axes) const;

    // Sums over one shared axis. The result's axes are this tensor's remaining
    // axes in order, followed by other's remaining axes in order.
    // Throws std::invalid_argument if the two axes differ in length.
    Tensor contract(const Tensor& other, std::size_t axis, std::size_t other_axis) const;

private:
    std::size_t offset(const std::vector<std::size_t>& index) const;
    std::vector<std::size_t> shape_;
    std::vector<std::size_t> strides_;
    std::vector<double> data_;
};
