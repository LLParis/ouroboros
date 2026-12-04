#pragma once
#include <string>

// Test helper (correct, do not change).
// A value type that counts its live instances and keeps a heap-allocated note.
struct Counted {
    static int live;
    int value;
    std::string note;
    Counted(int v = 0);
    Counted(const Counted& o);
    Counted(Counted&& o) noexcept;
    Counted& operator=(const Counted& o);
    Counted& operator=(Counted&& o) noexcept;
    ~Counted();
};

