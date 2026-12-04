#pragma once
#include "pool.hpp"

// Counts its own constructions and destructions. It cannot be copied, moved
// or default-constructed.
struct Pinned {
    static int built;
    static int destroyed;
    int value;
    explicit Pinned(int v) : value(v) { ++built; }
    ~Pinned() { ++destroyed; }
    Pinned(const Pinned&) = delete;
    Pinned& operator=(const Pinned&) = delete;
};

extern template class Pool<Pinned>;

// Fills a pool in another translation unit and returns the handles.
std::vector<Handle> fill(Pool<Pinned>& pool, int count);
