#pragma once
#include <cstddef>
#include <stdexcept>
#include <thread>
#include <vector>

#include "barrier.hpp"

// Inclusive scan: out[i] = init op in[0] op in[1] ... op in[i], evaluated left
// to right. op must be associative but need not be commutative. The work is
// split across `threads` threads, each owning one contiguous chunk, and every
// length is valid, including 0 and fewer elements than threads. Throws
// std::invalid_argument if threads is 0.
template <class T, class Op>
std::vector<T> parallel_scan(const std::vector<T>& in, T init, Op op, std::size_t threads) {
    if (threads == 0) throw std::invalid_argument("need at least one thread");
    const std::size_t n = in.size();
    std::vector<T> out(in);
    if (n == 0) return out;
    std::vector<T> totals(threads, init);
    std::vector<char> has(threads, 0);
    Barrier barrier(threads);
    auto work = [&](std::size_t id) {
        const std::size_t chunk = n / threads;
        const std::size_t lo = id * chunk, hi = lo + chunk;
        for (std::size_t i = lo + 1; i < hi; ++i) out[i] = op(out[i - 1], in[i]);
        T offset = init;
        for (std::size_t j = 0; j < id; ++j) {
            if (has[j]) offset = op(offset, totals[j]);
        }
        if (hi > lo) {
            totals[id] = out[hi - 1];
            has[id] = 1;
        }
        barrier.wait();
        for (std::size_t i = lo; i < hi; ++i) out[i] = op(out[i], offset);
    };
    std::vector<std::thread> pool;
    for (std::size_t id = 1; id < threads; ++id) pool.emplace_back(work, id);
    work(0);
    for (std::thread& t : pool) t.join();
    return out;
}
