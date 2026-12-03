#pragma once
#include <cstddef>
#include <stdexcept>
#include <thread>
#include <vector>

#include "parhist.hpp"

// Reduces `in` with `threads` threads. Thread i folds the elements of
// chunk_range(in.size(), threads, i) from left to right, and afterwards the
// chunk results are folded in chunk order, so that
//   result = init op in[0] op in[1] op ... op in[n - 1]
// op must be associative but need not be commutative. init need not be a
// neutral element of op: it is used exactly once, at the far left. An empty
// chunk contributes nothing, so every length is valid, including 0 (the
// result is init) and fewer elements than threads. Throws
// std::invalid_argument if threads is 0.
template <class T, class Op>
T parallel_reduce(const std::vector<T>& in, T init, Op op, std::size_t threads) {
    if (threads == 0) throw std::invalid_argument("need at least one thread");
    std::vector<T> partial(threads, init);
    std::vector<char> filled(threads, 0);
    std::vector<std::thread> workers;
    workers.reserve(threads);
    for (std::size_t id = 0; id < threads; ++id) {
        workers.emplace_back([&, id] {
            const auto [first, last] = chunk_range(in.size(), threads, id);
            if (first == last) return;
            T acc = in[first];
            for (std::size_t i = first + 1; i < last; ++i) acc = op(acc, in[i]);
            partial[id] = acc;
            filled[id] = 1;
        });
    }
    for (std::thread& w : workers) w.join();
    T total = init;
    for (std::size_t id = 0; id < threads; ++id) {
        if (filled[id]) total = op(total, partial[id]);
    }
    return total;
}
