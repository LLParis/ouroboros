#pragma once
#include <string>

#include "counted.hpp"

// Limits for the batch sender.
//
// The constants in Quota are ordinary objects with one address each. Code anywhere in
// the program may read them, bind references to them or take their addresses (as
// std::min, std::max and containers do), and always gets the same object.
struct Quota {
    // The most items one batch may hold.
    static constexpr int kMaxItems = 8;

    // Fewer waiting items than this are held back until more arrive.
    static constexpr int kMinItems = 2;

    // Milliseconds to wait before retry 0, 1, 2 and 3: 10, 20, 40 and 80.
    static constexpr int kBackoff[4] = {10, 20, 40, 80};

    // Every batch id starts with this text: "B-".
    static const std::string kPrefix;
};

// How many items go into the next batch when `waiting` items are queued: all of them,
// but never more than Quota::kMaxItems, and none when fewer than Quota::kMinItems wait.
int batch_size(int waiting);

// The wait before retry number `retry` (0 or more). Retries past the end of
// Quota::kBackoff wait as long as its last entry.
int backoff_ms(int retry);

// Hands out batch serial numbers. Serials count up by one across the whole program, and
// the first one is 1000.
class Serials {
public:
    // The serial the next call to take() will return.
    static int peek() { return next_; }
    static int take() { return next_++; }

private:
    static inline int next_ = 1000;
};

// Quota::kPrefix followed by a fresh serial, as in "B-1000".
std::string next_batch_id();

struct Batch : Counted<Batch> {
    std::string id;
    int items = 0;
};

// A batch with a fresh id and batch_size(waiting) items.
Batch make_batch(int waiting);

// "<alive> of <created> batches alive, next serial <serial>", from the counters of Batch
// and Serials::peek().
std::string audit_line();
