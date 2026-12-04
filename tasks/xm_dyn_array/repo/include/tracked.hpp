#pragma once
#include <string>

// Test helper (correct, do not change): an element type that counts its
// instances and can be told to throw.
//
// Tracked::live is the number of Tracked objects alive right now. A container
// that destroys an element twice, or forgets one, shows up in it.
//
// Tracked::fuse arms a failure: while fuse > 0, every copy construction and
// every move construction counts it down by one, and the construction that
// brings it to 0 throws std::runtime_error instead of constructing. Assignments
// never throw. The move constructor is deliberately NOT noexcept.
//
// A moved-from Tracked has value -1.
struct Tracked {
    static int live;
    static int copies;  // successful copy constructions so far
    static int moves;   // successful move constructions so far
    static int fuse;

    int value;
    std::string note;

    Tracked(int v = 0);
    Tracked(const Tracked& o);
    Tracked(Tracked&& o);
    Tracked& operator=(const Tracked& o);
    Tracked& operator=(Tracked&& o) noexcept;
    ~Tracked();

    static void reset_counters();
};

