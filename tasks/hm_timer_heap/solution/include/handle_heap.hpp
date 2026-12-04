#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "slot_table.hpp"

// A priority queue whose elements can be found again through handles.
//
// Rules. Each one holds after every member call, including one that throws.
//
//  P1 Order. top() and pop() give the element that no other element is less
//     than, by Less. Among elements of which neither is less than the other,
//     the one that entered first comes out first; an element entered when it
//     was pushed, or when it was last given a new value by update().
//
//  P2 Handles. push() returns a handle that names the new element until that
//     element leaves the queue by pop(), erase() or clear(), wherever the
//     queue keeps the element in the meantime. Afterwards the handle names
//     nothing, for good: contains() is false, get() is nullptr, erase() and
//     update() return false and change nothing. The same goes for handles
//     that never came from this queue.
//
//  P3 Slots. live_slots() == size() at all times, and slot_count() grows
//     only when an element is pushed while no earlier slot is free.
//
//  P4 Strong guarantee for push. If copying or moving the value throws, the
//     queue is exactly as it was, P3 included.
//
//  P5 Moves. A moved-from queue is empty and can be used again. Handles
//     issued before the move name the same elements in the queue that now
//     holds them, and nothing in the moved-from queue.
//
//  P6 Errors. top(), top_handle() and pop() on an empty queue throw
//     std::out_of_range.
template <typename T, typename Less = std::less<T>>
class HandleHeap {
public:
    HandleHeap() = default;
    explicit HandleHeap(Less less) : less_(std::move(less)) {}

    std::size_t size() const noexcept { return nodes_.size(); }
    bool empty() const noexcept { return nodes_.empty(); }
    std::size_t live_slots() const noexcept { return table_.live(); }
    std::size_t slot_count() const noexcept { return table_.slots(); }

    Handle push(const T& value) { return add(value); }
    Handle push(T&& value) { return add(std::move(value)); }

    const T& top() const {
        if (nodes_.empty()) throw std::out_of_range("HandleHeap::top");
        return nodes_.front().value;
    }

    Handle top_handle() const {
        if (nodes_.empty()) throw std::out_of_range("HandleHeap::top_handle");
        return table_.handle_of(nodes_.front().slot);
    }

    T pop() {
        if (nodes_.empty()) throw std::out_of_range("HandleHeap::pop");
        T out = std::move(nodes_.front().value);
        remove_at(0);
        return out;
    }

    bool contains(Handle h) const noexcept { return table_.valid(h); }

    const T* get(Handle h) const noexcept {
        return table_.valid(h) ? &nodes_[table_.position(h)].value : nullptr;
    }

    bool erase(Handle h) {
        if (!table_.valid(h)) return false;
        remove_at(table_.position(h));
        return true;
    }

    // Gives the element a new value. The handle keeps naming it.
    bool update(Handle h, T value) {
        if (!table_.valid(h)) return false;
        const std::size_t at = table_.position(h);
        nodes_[at].value = std::move(value);
        nodes_[at].seq = next_seq_++;
        restore(at);
        return true;
    }

    void clear() noexcept {
        nodes_.clear();
        table_.release_all();
    }

private:
    struct Node {
        T value;
        std::uint32_t slot;
        std::uint64_t seq;  // order of entry
    };

    bool before(const Node& a, const Node& b) const {
        if (less_(a.value, b.value)) return true;
        if (less_(b.value, a.value)) return false;
        return a.seq < b.seq;
    }

    template <typename U>
    Handle add(U&& value) {
        nodes_.push_back(Node{std::forward<U>(value), 0, next_seq_});
        Handle h;
        try {
            h = table_.acquire(nodes_.size() - 1);
        } catch (...) {
            nodes_.pop_back();
            throw;
        }
        nodes_.back().slot = h.slot;
        ++next_seq_;
        sift_up(nodes_.size() - 1);
        return h;
    }

    void swap_nodes(std::size_t a, std::size_t b) {
        std::swap(nodes_[a], nodes_[b]);
        table_.move_to(nodes_[a].slot, a);
        table_.move_to(nodes_[b].slot, b);
    }

    void sift_up(std::size_t i) {
        while (i > 0) {
            const std::size_t parent = (i - 1) / 2;
            if (!before(nodes_[i], nodes_[parent])) break;
            swap_nodes(i, parent);
            i = parent;
        }
    }

    void sift_down(std::size_t i) {
        for (;;) {
            std::size_t best = i;
            const std::size_t left = 2 * i + 1, right = left + 1;
            if (left < nodes_.size() && before(nodes_[left], nodes_[best])) best = left;
            if (right < nodes_.size() && before(nodes_[right], nodes_[best])) best = right;
            if (best == i) break;
            swap_nodes(i, best);
            i = best;
        }
    }

    // Puts the element at i where it belongs after its value changed.
    void restore(std::size_t i) {
        if (i > 0 && before(nodes_[i], nodes_[(i - 1) / 2])) sift_up(i);
        else sift_down(i);
    }

    void remove_at(std::size_t i) {
        table_.release(nodes_[i].slot);
        const std::size_t last = nodes_.size() - 1;
        if (i != last) {
            nodes_[i] = std::move(nodes_[last]);
            table_.move_to(nodes_[i].slot, i);
        }
        nodes_.pop_back();
        if (i < nodes_.size()) restore(i);
    }

    std::vector<Node> nodes_;
    SlotTable table_;
    Less less_{};
    std::uint64_t next_seq_ = 0;
};

