#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

// A dense matrix of doubles in row-major order. A data set is stored with
// one observation per ROW and one feature per COLUMN. This file is complete
// and correct; it is not part of the repair.
struct Mat {
    std::size_t rows = 0, cols = 0;
    std::vector<double> a;

    Mat() = default;
    Mat(std::size_t r, std::size_t c) : rows(r), cols(c), a(r * c, 0.0) {}

    // Builds a matrix from its entries listed row by row.
    static Mat of(std::size_t r, std::size_t c, std::vector<double> values) {
        if (values.size() != r * c) throw std::invalid_argument("Mat::of: wrong number of values");
        Mat m;
        m.rows = r;
        m.cols = c;
        m.a = std::move(values);
        return m;
    }

    double& at(std::size_t i, std::size_t j) { return a[i * cols + j]; }
    double at(std::size_t i, std::size_t j) const { return a[i * cols + j]; }
};

