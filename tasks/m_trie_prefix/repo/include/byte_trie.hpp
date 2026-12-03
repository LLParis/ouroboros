#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// A set of byte strings stored as a trie. A key may hold any byte values,
// including NUL and bytes above 0x7F, and the empty key is a valid key.
//
// These hold after every call:
//  - A node other than the root exists only while at least one stored key ends
//    at it or passes through it. node_count() counts those nodes, so a trie
//    with no keys, or with only the empty key, has node_count() 0.
//  - count_prefix(p) is exactly the number of stored keys that start with p.
//    A key starts with itself, and every key starts with the empty prefix.
//  - size() is the number of stored keys.
//  - Nothing is leaked and no freed node is ever reached.
class ByteTrie {
public:
    ByteTrie();
    ~ByteTrie();
    ByteTrie(const ByteTrie&) = delete;
    ByteTrie& operator=(const ByteTrie&) = delete;

    // Stores key. Returns true if it was not stored before. Storing a key that
    // is already present returns false and changes nothing at all.
    bool insert(std::string_view key);

    // Removes key. Returns true if it was stored. Removing a key that is not
    // stored returns false and changes nothing, even when other keys start
    // with it or it starts with other keys.
    bool erase(std::string_view key);

    bool contains(std::string_view key) const;
    std::size_t count_prefix(std::string_view prefix) const;

    // Every stored key that starts with prefix, in ascending order. Bytes
    // compare as unsigned values, so "a\x80" comes after "az", and a key comes
    // before every longer key that starts with it.
    std::vector<std::string> keys_with_prefix(std::string_view prefix) const;

    std::size_t size() const { return root_->pass; }
    std::size_t node_count() const { return nodes_; }

    // Removes every key. The trie is then empty and can be used again.
    void clear();

private:
    struct Node {
        char label = 0;
        bool terminal = false;    // a stored key ends here
        std::size_t pass = 0;     // stored keys in this subtree, this node included
        Node* child = nullptr;    // first child; children are kept sorted by label
        Node* sibling = nullptr;  // next child of the same parent
    };

    // Frees first, the siblings after it and everything below them.
    static void free_chain(Node* first);
    static void collect(const Node* from, std::string& stem, std::vector<std::string>& out);
    const Node* walk(std::string_view key) const;

    Node* root_;
    std::size_t nodes_ = 0;
};

