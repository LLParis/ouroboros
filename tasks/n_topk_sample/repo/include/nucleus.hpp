#pragma once
#include <cstddef>
#include <vector>

// Filters for a vector w of sampling weights, one per token. The weights need
// not be normalized: every threshold below refers to the normalized weight
// w[i] / sum(w).
//
// Every function first checks w and throws std::invalid_argument if it is
// empty, has a negative or non-finite entry, or sums to zero.
//
// Ranking rule, used wherever entries are ordered: a larger weight ranks
// first, and among equal weights the lower index ranks first.

// Keeps the k highest-ranked entries, sets every other entry to exactly 0 and
// scales the kept ones so that the result sums to 1. Ties at the cut are
// decided by the ranking rule, so the result never has more than k nonzero
// entries. A k of w.size() or more keeps everything. Throws
// std::invalid_argument if k is 0.
std::vector<double> top_k_filter(const std::vector<double>& w, std::size_t k);

// Nucleus (top-p) filter. Walks the entries in rank order while adding up
// their weights, and keeps every entry up to and including the first one at
// which (weight added up so far) / sum(w) >= top_p. So the entry that crosses
// the threshold is kept and at least one entry is always kept. Every other
// entry is set to exactly 0 and the kept ones are scaled so that the result
// sums to 1. Throws std::invalid_argument unless 0 < top_p <= 1.
std::vector<double> top_p_filter(const std::vector<double>& w, double top_p);

// Inverse-CDF sampling from a uniform number u in [0, 1): returns the smallest
// index i with (w[0] + ... + w[i]) / sum(w) > u, a strict comparison, so an
// entry of weight 0 is never returned. If rounding leaves no such index, the
// last index with a positive weight is returned. Throws std::invalid_argument
// unless 0 <= u < 1.
std::size_t sample_index(const std::vector<double>& w, double u);
