#pragma once
#include <cstddef>
#include <vector>

struct Mat {
    std::size_t rows, cols;
    std::vector<double> v;
    Mat(std::size_t r, std::size_t c) : rows(r), cols(c), v(r * c, 0.0) {}
    double& operator()(std::size_t r, std::size_t c) { return v[r * cols + c]; }
    double operator()(std::size_t r, std::size_t c) const { return v[r * cols + c]; }
};

// Softmax of one row. Entries may be -infinity (probability 0) as long as at
// least one is finite. The result is finite and sums to 1 for any such input,
// however large or spread out the logits are.
std::vector<double> softmax(const std::vector<double>& logits);

// -log softmax(logits)[target], finite and accurate even when that probability
// is too small to represent as a double.
double cross_entropy(const std::vector<double>& logits, std::size_t target);

// Scaled dot-product attention. q is m x d, k is n x d, v is n x e; m and n may
// differ. The result is m x e: row i is the softmax over keys j of
// q_i . k_j / sqrt(d), applied to the rows of v. mask is m x n or null; a zero
// at (i, j) means query i must not attend to key j. A query with every key
// masked gets an all-zero output row. Throws std::invalid_argument on
// mismatched shapes.
Mat attention(const Mat& q, const Mat& k, const Mat& v, const Mat* mask);

// Multi-head attention. The columns of q and k (and of v) are split into
// `heads` equal contiguous slices; head h runs attention() on slice h of q, k
// and v and writes slice h of the output columns, so each head is scaled by
// the square root of its own slice width. Throws std::invalid_argument unless
// heads is positive and divides both d and e.
Mat multi_head(const Mat& q, const Mat& k, const Mat& v, std::size_t heads, const Mat* mask);
