#pragma once
#include <string>

// Test helper (correct, do not change).
// A value type that counts its live instances and keeps a heap-allocated
// note. While Counted::fuse > 0 every copy construction counts it down, and
// the copy that brings it to 0 throws std::runtime_error. Moves never throw.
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

