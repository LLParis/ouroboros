#pragma once
#include <cstddef>
#include <vector>

// Binary min-heap of ids in 0..capacity-1, each with a priority. The next entry
// is the one with the smallest priority; equal priorities go by smaller id.
class IndexedHeap {
public:
    explicit IndexedHeap(std::size_t capacity);

    std::size_t size() const { return heap_.size(); }
    bool contains(int id) const;

    // Throws std::invalid_argument if id is out of range or already present.
    void push(int id, long priority);

    // Lowers the priority of id. Equal is allowed and changes nothing. Throws
    // std::invalid_argument if id is out of range or absent, or if priority is
    // greater than the current one. A failed call changes nothing.
    void decrease_key(int id, long priority);

    // Sets the priority of id to any value. Same id errors as decrease_key.
    void update(int id, long priority);

    // The next id, without removing it. Throws std::out_of_range when empty.
    int top() const;

    // Removes and returns the next id. Throws std::out_of_range when empty.
    int pop();

    // Removes id from anywhere in the heap. Returns false if it was absent or
    // out of range. The other entries keep their priorities and their order.
    bool erase(int id);

    // Priority of a present id. Throws std::invalid_argument otherwise.
    long priority(int id) const;

private:
    bool less(int a, int b) const;
    void swap_nodes(std::size_t a, std::size_t b);
    void sift_up(std::size_t i);
    void sift_down(std::size_t i);
    void remove_at(std::size_t i);

    std::vector<int> heap_;
    std::vector<long> pos_;
    std::vector<long> prio_;
};

