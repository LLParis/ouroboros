#pragma once
#include <cstddef>
#include <vector>

// Holds results that arrive out of order and releases them in sequence
// order 0, 1, 2, ... It is NOT thread-safe; its owner serializes access.
//
// The buffer has a sliding window: with next() == n it accepts exactly the
// sequence numbers n .. n + capacity - 1, each at most once. The window
// slides forever: there is no limit on how many values pass through.
class ReorderBuffer {
public:
    // Throws std::invalid_argument if capacity is 0.
    explicit ReorderBuffer(std::size_t capacity);

    // True if put(seq, ...) would be accepted right now.
    bool accepts(std::size_t seq) const;

    // Stores the value for seq. Throws std::out_of_range if seq is outside
    // the window and std::logic_error if seq is already stored.
    void put(std::size_t seq, double value);

    // If the value for next() is stored: moves it to `value`, advances next()
    // by one and returns true. Otherwise returns false and changes nothing.
    bool pop_ready(double& value);

    // The sequence number that pop_ready will release next.
    std::size_t next() const { return next_; }

    // How many values are stored right now.
    std::size_t stored() const;

private:
    std::vector<double> slots_;
    std::vector<char> full_;
    std::size_t next_ = 0;
};
