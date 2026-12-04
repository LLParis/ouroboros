#pragma once

// A running sum of doubles that also tracks the rounding error of the
// additions.
//
// Accuracy: let S be the exact (real-number) sum of all terms added so far,
// directly or through merge. value() must equal S up to an error of at most
// 1e-15 * |S| + 1e-24 * (sum of the magnitudes of the terms), and the
// result must not depend on how large the terms are relative to each other
// or to the running total. Examples that must hold exactly: adding 1, 1e100,
// 1, -1e100 (in this order) gives 2; adding 0.1 ten times gives 1.0.
class CompensatedSum {
public:
    // Adds one term. Throws std::invalid_argument if x is not finite; the
    // sum is then unchanged.
    void add(double x);

    // Adds every term that `other` has received, with the same accuracy
    // guarantee as if they had been added here one by one. `other` is left
    // unchanged.
    void merge(const CompensatedSum& other);

    // The sum; 0.0 when nothing has been added.
    double value() const;

private:
    double sum_ = 0.0;
    double comp_ = 0.0;
};

