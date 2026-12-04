#pragma once
#include <cstddef>
#include <string>

// An ordered map from int to std::string, stored as a B+ tree.
//
// Contract.
//
//  T1 Shape. Values live only in leaves. All leaves are at the same depth.
//     height() is the number of levels: 0 for an empty map, 1 when the root
//     is a leaf. Every node except the root holds between kMinKeys and
//     kMaxKeys keys. A root leaf holds 1 to kMaxKeys keys; an internal root
//     holds 1 to kMaxKeys keys. An internal node with n keys has exactly
//     n + 1 children. The keys inside a node are strictly increasing.
//
//  T2 Separators. In an internal node with keys k[0..n) and children
//     c[0..n], every key under c[i] is smaller than k[i], and every key
//     under c[i + 1] is greater than or equal to k[i].
//
//  T3 Leaf chain. Starting at the leftmost leaf and following next visits
//     every leaf of the tree exactly once, in ascending key order; the last
//     leaf's next is nullptr. Iteration walks this chain.
//
//  T4 Ownership. The map owns its nodes and frees a node as soon as it is no
//     longer part of the tree. node_count() is the number of nodes the map
//     owns; live_nodes() is the number of nodes that exist in all maps
//     together. An empty map owns no nodes and root() is nullptr.
//
//  T5 Updates. insert() adds the key with a copy of value and returns true,
//     or returns false and changes no stored value when the key is already
//     present; value may refer to a value stored in this map. erase()
//     removes the key and returns whether it was present. find() returns the
//     stored value or nullptr. T1 to T4 hold after every call. Any insert or
//     erase invalidates iterators and pointers into the map.
//
//  T6 Iteration. begin() to end() visits the pairs in ascending key order.
//     lower_bound(k) is the first pair whose key is not less than k, or end().
//
//  T7 Copies and moves. A copy is deep: it has the same pairs, the same
//     shape, and shares no node with the original, so changing or destroying
//     either never affects the other. A moved-from map is empty and usable.
//     Self-assignment, by copy or by move, changes nothing.
class BTreeMap {
public:
    static constexpr int kMaxKeys = 5;
    static constexpr int kMinKeys = 2;

    struct Node {
        bool leaf = true;
        int count = 0;
        int keys[kMaxKeys] = {};
        std::string values[kMaxKeys];        // used in leaves only
        Node* children[kMaxKeys + 1] = {};   // used in internal nodes only
        Node* next = nullptr;                // used in leaves only
    };

    class const_iterator {
    public:
        const_iterator() = default;
        int key() const { return leaf_->keys[pos_]; }
        const std::string& value() const { return leaf_->values[pos_]; }
        const_iterator& operator++() {
            if (++pos_ >= leaf_->count) {
                leaf_ = leaf_->next;
                pos_ = 0;
            }
            return *this;
        }
        bool operator==(const const_iterator& other) const = default;

    private:
        friend class BTreeMap;
        const_iterator(const Node* leaf, int pos) : leaf_(leaf), pos_(pos) {}
        const Node* leaf_ = nullptr;
        int pos_ = 0;
    };

    BTreeMap() = default;
    BTreeMap(const BTreeMap& other);
    BTreeMap(BTreeMap&& other) noexcept;
    BTreeMap& operator=(const BTreeMap& other);
    BTreeMap& operator=(BTreeMap&& other) noexcept;
    ~BTreeMap();

    bool insert(int key, const std::string& value);
    bool erase(int key);
    std::string* find(int key);
    const std::string* find(int key) const;
    bool contains(int key) const { return find(key) != nullptr; }
    void clear();

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    int height() const;
    std::size_t node_count() const { return nodes_; }
    const Node* root() const { return root_; }
    static long live_nodes();

    const_iterator begin() const;
    const_iterator end() const { return const_iterator(); }
    const_iterator lower_bound(int key) const;

    void swap(BTreeMap& other) noexcept;

private:
    Node* make_node(bool leaf);
    void free_node(Node* n);
    void free_tree(Node* n);
    Node* copy_tree(const Node* src, Node*& last_leaf);
    void split_child(Node* parent, int i);
    int fix_child(Node* parent, int i);
    void borrow_from_left(Node* parent, int i);
    void borrow_from_right(Node* parent, int i);
    void merge(Node* parent, int i);

    Node* root_ = nullptr;
    std::size_t size_ = 0;
    std::size_t nodes_ = 0;
};

