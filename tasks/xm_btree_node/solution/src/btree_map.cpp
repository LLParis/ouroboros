#include "btree_map.hpp"

#include <utility>

static long g_live = 0;

long BTreeMap::live_nodes() { return g_live; }

// Number of keys in n that are <= key: the child to descend into.
static int child_index(const BTreeMap::Node* n, int key) {
    int i = 0;
    while (i < n->count && n->keys[i] <= key) ++i;
    return i;
}

// Number of keys in n that are < key.
static int lower_index(const BTreeMap::Node* n, int key) {
    int i = 0;
    while (i < n->count && n->keys[i] < key) ++i;
    return i;
}

BTreeMap::Node* BTreeMap::make_node(bool leaf) {
    Node* n = new Node;
    n->leaf = leaf;
    ++g_live;
    ++nodes_;
    return n;
}

void BTreeMap::free_node(Node* n) {
    delete n;
    --g_live;
    --nodes_;
}

void BTreeMap::free_tree(Node* n) {
    if (!n) return;
    if (!n->leaf) {
        for (int i = 0; i <= n->count; ++i) free_tree(n->children[i]);
    }
    free_node(n);
}

BTreeMap::Node* BTreeMap::copy_tree(const Node* src, Node*& last_leaf) {
    if (!src) return nullptr;
    Node* n = make_node(src->leaf);
    n->count = src->count;
    for (int j = 0; j < src->count; ++j) {
        n->keys[j] = src->keys[j];
        if (src->leaf) n->values[j] = src->values[j];
    }
    if (src->leaf) {
        if (last_leaf) last_leaf->next = n;
        last_leaf = n;
    } else {
        for (int j = 0; j <= src->count; ++j) n->children[j] = copy_tree(src->children[j], last_leaf);
    }
    return n;
}

BTreeMap::BTreeMap(const BTreeMap& other) : size_(other.size_) {
    Node* last = nullptr;
    root_ = copy_tree(other.root_, last);
}

BTreeMap::BTreeMap(BTreeMap&& other) noexcept : root_(other.root_), size_(other.size_), nodes_(other.nodes_) {
    other.root_ = nullptr;
    other.size_ = 0;
    other.nodes_ = 0;
}

BTreeMap& BTreeMap::operator=(const BTreeMap& other) {
    if (this != &other) {
        BTreeMap tmp(other);
        swap(tmp);
    }
    return *this;
}

BTreeMap& BTreeMap::operator=(BTreeMap&& other) noexcept {
    if (this != &other) {
        clear();
        swap(other);
    }
    return *this;
}

BTreeMap::~BTreeMap() { clear(); }

void BTreeMap::swap(BTreeMap& other) noexcept {
    std::swap(root_, other.root_);
    std::swap(size_, other.size_);
    std::swap(nodes_, other.nodes_);
}

void BTreeMap::clear() {
    free_tree(root_);
    root_ = nullptr;
    size_ = 0;
}

int BTreeMap::height() const {
    int h = 0;
    for (const Node* n = root_; n; n = n->leaf ? nullptr : n->children[0]) ++h;
    return h;
}

const std::string* BTreeMap::find(int key) const {
    const Node* n = root_;
    if (!n) return nullptr;
    while (!n->leaf) n = n->children[child_index(n, key)];
    const int i = lower_index(n, key);
    if (i < n->count && n->keys[i] == key) return &n->values[i];
    return nullptr;
}

std::string* BTreeMap::find(int key) { return const_cast<std::string*>(std::as_const(*this).find(key)); }

BTreeMap::const_iterator BTreeMap::begin() const {
    const Node* n = root_;
    if (!n) return end();
    while (!n->leaf) n = n->children[0];
    return const_iterator(n, 0);
}

BTreeMap::const_iterator BTreeMap::lower_bound(int key) const {
    const Node* n = root_;
    if (!n) return end();
    while (!n->leaf) n = n->children[child_index(n, key)];
    const int i = lower_index(n, key);
    if (i == n->count) return const_iterator(n->next, 0);
    return const_iterator(n, i);
}

// Splits the full child i of parent, which has room for one more key.
void BTreeMap::split_child(Node* parent, int i) {
    Node* child = parent->children[i];
    Node* right = make_node(child->leaf);
    int sep;
    if (child->leaf) {
        const int keep = kMaxKeys / 2;
        right->count = child->count - keep;
        for (int j = 0; j < right->count; ++j) {
            right->keys[j] = child->keys[keep + j];
            right->values[j] = std::move(child->values[keep + j]);
        }
        child->count = keep;
        right->next = child->next;
        child->next = right;
        sep = right->keys[0];
    } else {
        const int mid = kMaxKeys / 2;
        sep = child->keys[mid];
        right->count = child->count - mid - 1;
        for (int j = 0; j < right->count; ++j) right->keys[j] = child->keys[mid + 1 + j];
        for (int j = 0; j <= right->count; ++j) right->children[j] = child->children[mid + 1 + j];
        child->count = mid;
    }
    for (int j = parent->count; j > i; --j) {
        parent->keys[j] = parent->keys[j - 1];
        parent->children[j + 1] = parent->children[j];
    }
    parent->keys[i] = sep;
    parent->children[i + 1] = right;
    ++parent->count;
}

bool BTreeMap::insert(int key, const std::string& value) {
    if (contains(key)) return false;
    const std::string copy(value);
    if (!root_) root_ = make_node(true);
    if (root_->count == kMaxKeys) {
        Node* top = make_node(false);
        top->children[0] = root_;
        root_ = top;
        split_child(top, 0);
    }
    Node* n = root_;
    while (!n->leaf) {
        int i = child_index(n, key);
        if (n->children[i]->count == kMaxKeys) {
            split_child(n, i);
            if (key >= n->keys[i]) ++i;
        }
        n = n->children[i];
    }
    const int pos = lower_index(n, key);
    for (int j = n->count; j > pos; --j) {
        n->keys[j] = n->keys[j - 1];
        n->values[j] = std::move(n->values[j - 1]);
    }
    n->keys[pos] = key;
    n->values[pos] = std::move(copy);
    ++n->count;
    ++size_;
    return true;
}

void BTreeMap::borrow_from_left(Node* parent, int i) {
    Node* c = parent->children[i];
    Node* l = parent->children[i - 1];
    if (c->leaf) {
        for (int j = c->count; j > 0; --j) {
            c->keys[j] = c->keys[j - 1];
            c->values[j] = std::move(c->values[j - 1]);
        }
        c->keys[0] = l->keys[l->count - 1];
        c->values[0] = std::move(l->values[l->count - 1]);
        --l->count;
        ++c->count;
        parent->keys[i - 1] = c->keys[0];
    } else {
        for (int j = c->count; j > 0; --j) c->keys[j] = c->keys[j - 1];
        for (int j = c->count + 1; j > 0; --j) c->children[j] = c->children[j - 1];
        c->keys[0] = parent->keys[i - 1];
        c->children[0] = l->children[l->count];
        parent->keys[i - 1] = l->keys[l->count - 1];
        --l->count;
        ++c->count;
    }
}

void BTreeMap::borrow_from_right(Node* parent, int i) {
    Node* c = parent->children[i];
    Node* r = parent->children[i + 1];
    if (c->leaf) {
        c->keys[c->count] = r->keys[0];
        c->values[c->count] = std::move(r->values[0]);
        ++c->count;
        for (int j = 0; j + 1 < r->count; ++j) {
            r->keys[j] = r->keys[j + 1];
            r->values[j] = std::move(r->values[j + 1]);
        }
        --r->count;
        parent->keys[i] = r->keys[0];
    } else {
        c->keys[c->count] = parent->keys[i];
        c->children[c->count + 1] = r->children[0];
        ++c->count;
        parent->keys[i] = r->keys[0];
        for (int j = 0; j + 1 < r->count; ++j) r->keys[j] = r->keys[j + 1];
        for (int j = 0; j < r->count; ++j) r->children[j] = r->children[j + 1];
        --r->count;
    }
}

// Merges child i + 1 of parent into child i.
void BTreeMap::merge(Node* parent, int i) {
    Node* l = parent->children[i];
    Node* r = parent->children[i + 1];
    if (l->leaf) {
        for (int j = 0; j < r->count; ++j) {
            l->keys[l->count + j] = r->keys[j];
            l->values[l->count + j] = std::move(r->values[j]);
        }
        l->count += r->count;
        l->next = r->next;
    } else {
        l->keys[l->count] = parent->keys[i];
        for (int j = 0; j < r->count; ++j) l->keys[l->count + 1 + j] = r->keys[j];
        for (int j = 0; j <= r->count; ++j) l->children[l->count + 1 + j] = r->children[j];
        l->count += r->count + 1;
    }
    for (int j = i; j + 1 < parent->count; ++j) {
        parent->keys[j] = parent->keys[j + 1];
        parent->children[j + 1] = parent->children[j + 2];
    }
    --parent->count;
    free_node(r);
}

// Makes sure child i of parent can lose a key. Returns the index of the
// child that now covers the keys child i covered.
int BTreeMap::fix_child(Node* parent, int i) {
    if (i > 0 && parent->children[i - 1]->count > kMinKeys) {
        borrow_from_left(parent, i);
        return i;
    }
    if (i < parent->count && parent->children[i + 1]->count > kMinKeys) {
        borrow_from_right(parent, i);
        return i;
    }
    if (i < parent->count) {
        merge(parent, i);
        return i;
    }
    merge(parent, i - 1);
    return i - 1;
}

bool BTreeMap::erase(int key) {
    if (!contains(key)) return false;
    Node* n = root_;
    while (!n->leaf) {
        int i = child_index(n, key);
        if (n->children[i]->count <= kMinKeys) i = fix_child(n, i);
        n = n->children[i];
    }
    const int pos = lower_index(n, key);
    for (int j = pos; j + 1 < n->count; ++j) {
        n->keys[j] = n->keys[j + 1];
        n->values[j] = std::move(n->values[j + 1]);
    }
    --n->count;
    n->values[n->count] = std::string();
    --size_;
    if (root_->count == 0) {
        Node* old = root_;
        root_ = old->leaf ? nullptr : old->children[0];
        free_node(old);
    }
    return true;
}

