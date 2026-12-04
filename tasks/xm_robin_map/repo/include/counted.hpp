#pragma once
#include <cstddef>
#include <string>

// Test helpers (correct, do not change).

// A value type that counts its live instances and can be told to throw.
// While Counted::fuse > 0 every copy construction counts it down, and the
// copy that brings it to 0 throws std::runtime_error. Moves never throw.
struct Counted {
    static int live;
    static int fuse;
    int value;
    std::string note;
    Counted(int v = 0);
    Counted(const Counted& o);
    Counted(Counted&& o) noexcept;
    Counted& operator=(const Counted& o);
    Counted& operator=(Counted&& o) noexcept;
    ~Counted();
};

// A hash for int keys that tests can steer: the hash of k is k / 100, so
// keys 300..399 all have hash 3.
struct BucketHash {
    std::size_t operator()(int k) const noexcept { return static_cast<std::size_t>(k / 100); }
};

