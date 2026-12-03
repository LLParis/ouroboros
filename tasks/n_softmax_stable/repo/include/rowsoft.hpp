#pragma once
#include <cstddef>
#include <vector>

// A batch of logits in row-major order: entry (r, c) is z[r * cols + c]. Each
// row is one example and each column is one class.
struct LogitBatch {
    std::size_t rows, cols;
    std::vector<double> z;
};

// Which entries take part. Either empty, meaning every entry is open, or one
// flag per entry in the same layout as the logits; a zero flag closes the entry.
using OpenFlags = std::vector<unsigned char>;

// Probabilities, normalized along each row, with temperature T:
//   p(r, c) = exp(z(r, c) / T) / sum over the open k of exp(z(r, k) / T)
// A closed entry gets probability exactly 0 and takes no part in the sum, so
// the open entries of every row add up to 1. The result is finite for any
// finite logits, however large their magnitude.
std::vector<double> row_softmax(const LogitBatch& batch, double temperature, const OpenFlags& open);

// log p(r, c) for the p defined above, that is z(r, c) / T minus the log of
// the row's sum of exp(z(r, k) / T) over its open entries. A closed entry gets
// -infinity. The value stays accurate when p itself is too small to be a double.
std::vector<double> row_log_softmax(const LogitBatch& batch, double temperature, const OpenFlags& open);

// The mean over the rows of -log p(r, labels[r]), with the accuracy of
// row_log_softmax.
double mean_cross_entropy(const LogitBatch& batch, const std::vector<std::size_t>& labels,
                          double temperature, const OpenFlags& open);

// Errors, for all three functions:
//   std::invalid_argument  rows or cols is 0, z does not hold rows * cols
//                          values, open has a length other than 0 or
//                          rows * cols, the temperature is not a finite
//                          positive number, or labels does not have exactly
//                          one entry per row
//   std::out_of_range      a label is not below cols
//   std::domain_error      a row has no open entry, or a label names a closed
//                          entry
