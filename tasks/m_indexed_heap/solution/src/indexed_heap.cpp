#include "indexed_heap.hpp"

#include <stdexcept>
#include <utility>

IndexedHeap::IndexedHeap(std::size_t capacity) : pos_(capacity, -1), prio_(capacity, 0) {}

bool IndexedHeap::contains(int id) const {
    return id >= 0 && static_cast<std::size_t>(id) < pos_.size() && pos_[id] >= 0;
}

bool IndexedHeap::less(int a, int b) const {
    return prio_[a] < prio_[b] || (prio_[a] == prio_[b] && a < b);
}

void IndexedHeap::swap_nodes(std::size_t a, std::size_t b) {
    std::swap(heap_[a], heap_[b]);
    pos_[heap_[a]] = static_cast<long>(a);
    pos_[heap_[b]] = static_cast<long>(b);
}

void IndexedHeap::sift_up(std::size_t i) {
    while (i > 0) {
        std::size_t parent = (i - 1) / 2;
        if (!less(heap_[i], heap_[parent])) return;
        swap_nodes(i, parent);
        i = parent;
    }
}

void IndexedHeap::sift_down(std::size_t i) {
    while (true) {
        std::size_t l = 2 * i + 1, r = l + 1, best = i;
        if (l < heap_.size() && less(heap_[l], heap_[best])) best = l;
        if (r < heap_.size() && less(heap_[r], heap_[best])) best = r;
        if (best == i) return;
        swap_nodes(i, best);
        i = best;
    }
}

void IndexedHeap::remove_at(std::size_t i) {
    int moved = heap_.back();
    pos_[heap_[i]] = -1;
    heap_.pop_back();
    if (i < heap_.size()) {
        heap_[i] = moved;
        pos_[moved] = static_cast<long>(i);
        sift_up(i);
        sift_down(static_cast<std::size_t>(pos_[moved]));
    }
}

void IndexedHeap::push(int id, long priority) {
    if (id < 0 || static_cast<std::size_t>(id) >= pos_.size() || pos_[id] >= 0) {
        throw std::invalid_argument("bad id");
    }
    prio_[id] = priority;
    heap_.push_back(id);
    pos_[id] = static_cast<long>(heap_.size() - 1);
    sift_up(heap_.size() - 1);
}

void IndexedHeap::decrease_key(int id, long priority) {
    if (!contains(id) || priority > prio_[id]) {
        throw std::invalid_argument("bad decrease");
    }
    prio_[id] = priority;
    sift_up(static_cast<std::size_t>(pos_[id]));
}

void IndexedHeap::update(int id, long priority) {
    if (!contains(id)) throw std::invalid_argument("absent id");
    long old = prio_[id];
    prio_[id] = priority;
    if (priority < old) sift_up(static_cast<std::size_t>(pos_[id]));
    else sift_down(static_cast<std::size_t>(pos_[id]));
}

int IndexedHeap::top() const {
    if (heap_.empty()) throw std::out_of_range("empty");
    return heap_[0];
}

int IndexedHeap::pop() {
    int id = top();
    remove_at(0);
    return id;
}

bool IndexedHeap::erase(int id) {
    if (!contains(id)) return false;
    remove_at(static_cast<std::size_t>(pos_[id]));
    return true;
}

long IndexedHeap::priority(int id) const {
    if (!contains(id)) throw std::invalid_argument("absent id");
    return prio_[id];
}

