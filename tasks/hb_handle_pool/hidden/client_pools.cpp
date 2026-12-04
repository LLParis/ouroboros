#include "client_pools.hpp"

int Pinned::built = 0;
int Pinned::destroyed = 0;

template class Pool<Pinned>;

std::vector<Handle> fill(Pool<Pinned>& pool, int count) {
    std::vector<Handle> handles;
    for (int i = 0; i < count; ++i) handles.push_back(pool.emplace(i));
    return handles;
}
