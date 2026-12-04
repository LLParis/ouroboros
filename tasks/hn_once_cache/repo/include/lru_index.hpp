#pragma once
#include <cstddef>
#include <list>
#include <unordered_map>
#include <vector>

// The recency order of a set of int keys. NOT thread-safe; the owner
// serializes access. Every operation must leave the index consistent: the
// keys reported by order() are exactly the keys for which contains() is
// true, each once.
class LruIndex {
public:
    // Makes key the most recently used one, inserting it if it is absent.
    void touch(int key);

    // Removes key wherever it stands in the order. Returns whether it was
    // present. The relative order of the other keys does not change.
    bool erase(int key);

    bool contains(int key) const;
    std::size_t size() const;

    // The least recently used key. Throws std::logic_error if empty.
    int oldest() const;

    // All keys, least recently used first.
    std::vector<int> order() const;

private:
    std::list<int> order_;
    std::unordered_map<int, std::list<int>::iterator> where_;
};
