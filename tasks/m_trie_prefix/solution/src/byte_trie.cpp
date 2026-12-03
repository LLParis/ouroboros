#include "byte_trie.hpp"

static bool label_before(char a, char b) {
    return static_cast<unsigned char>(a) < static_cast<unsigned char>(b);
}

ByteTrie::ByteTrie() : root_(new Node) {}

ByteTrie::~ByteTrie() {
    free_chain(root_->child);
    delete root_;
}

void ByteTrie::free_chain(Node* first) {
    while (first) {
        Node* next = first->sibling;
        free_chain(first->child);
        delete first;
        first = next;
    }
}

const ByteTrie::Node* ByteTrie::walk(std::string_view key) const {
    const Node* at = root_;
    for (char b : key) {
        const Node* c = at->child;
        while (c && c->label != b) c = c->sibling;
        if (!c) return nullptr;
        at = c;
    }
    return at;
}

bool ByteTrie::insert(std::string_view key) {
    if (contains(key)) return false;
    Node* at = root_;
    ++at->pass;
    for (char b : key) {
        Node** link = &at->child;
        while (*link && label_before((*link)->label, b)) link = &(*link)->sibling;
        if (!*link || (*link)->label != b) {
            Node* fresh = new Node;
            fresh->label = b;
            fresh->sibling = *link;
            *link = fresh;
            ++nodes_;
        }
        at = *link;
        ++at->pass;
    }
    at->terminal = true;
    return true;
}

bool ByteTrie::erase(std::string_view key) {
    if (!contains(key)) return false;
    Node* at = root_;
    --at->pass;
    for (std::size_t i = 0; i < key.size(); ++i) {
        Node** link = &at->child;
        while ((*link)->label != key[i]) link = &(*link)->sibling;
        Node* next = *link;
        if (--next->pass == 0) {
            // Nothing is stored below here any more: drop the rest of the path.
            *link = next->sibling;
            next->sibling = nullptr;
            free_chain(next);
            nodes_ -= key.size() - i;
            return true;
        }
        at = next;
    }
    at->terminal = false;
    return true;
}

bool ByteTrie::contains(std::string_view key) const {
    const Node* n = walk(key);
    return n && n->terminal;
}

std::size_t ByteTrie::count_prefix(std::string_view prefix) const {
    const Node* n = walk(prefix);
    return n ? n->pass : 0;
}

void ByteTrie::collect(const Node* from, std::string& stem, std::vector<std::string>& out) {
    if (from->terminal) out.push_back(stem);
    for (const Node* c = from->child; c; c = c->sibling) {
        stem.push_back(c->label);
        collect(c, stem, out);
        stem.pop_back();
    }
}

std::vector<std::string> ByteTrie::keys_with_prefix(std::string_view prefix) const {
    std::vector<std::string> out;
    const Node* n = walk(prefix);
    if (!n) return out;
    std::string stem(prefix);
    collect(n, stem, out);
    return out;
}

void ByteTrie::clear() {
    free_chain(root_->child);
    root_->child = nullptr;
    root_->terminal = false;
    root_->pass = 0;
    nodes_ = 0;
}

