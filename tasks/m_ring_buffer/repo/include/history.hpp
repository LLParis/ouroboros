#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "ring.hpp"

// Remembers the most recent commands, up to a limit. Older ones fall off.
class History {
public:
    explicit History(std::size_t limit);

    // Stores line as the newest entry, unless it equals the current newest entry.
    void add(std::string line);

    // Removes and returns the newest entry, or an empty string when there is none.
    std::string undo();

    // Stores line as the oldest entry. If the history is full, the newest entry
    // is discarded to make room.
    void restore_oldest(std::string line);

    // Newest first, at most n entries.
    std::vector<std::string> recent(std::size_t n) const;

    // An independent copy of the entries, oldest at index 0.
    Ring<std::string> snapshot() const { return ring_; }

    std::size_t dropped() const { return ring_.dropped(); }

private:
    Ring<std::string> ring_;
};

