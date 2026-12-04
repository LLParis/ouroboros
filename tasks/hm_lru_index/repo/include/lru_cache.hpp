#pragma once
#include <cstddef>
#include <functional>
#include <list>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

// A least-recently-used cache from K to V.
//
// Contract.
//
//  L1 Recency. The entries form one recency order. put() and get() make their
//     key the most recently used entry, whether the key was new or not.
//     peek(), contains(), keys(), a lookup that misses and the eviction hook
//     never change the order.
//
//  L2 Capacity. The cache never holds more than capacity() entries. When
//     put() adds a key that is not present to a full cache, the least
//     recently used entry is evicted to make room. Giving an existing key a
//     new value never evicts anything. set_capacity() evicts least recently
//     used entries until the size fits. A cache with capacity 0 holds
//     nothing: put() stores nothing and returns nullptr.
//
//  L3 Evictions. Every entry removed to respect the capacity, by put() or by
//     set_capacity(), is counted by evictions() and, if a hook is set, is
//     handed to the hook while it is still intact, least recently used
//     first. erase(), pop_oldest(), clear(), overwriting a value and
//     destroying the cache are not evictions and never call the hook. The
//     hook must not change the cache.
//
//  L4 Stability. A pointer returned by put() or get() points at the stored
//     value and stays valid, at the same address, for as long as that entry
//     stays in the cache, whatever else is done to the cache meanwhile;
//     overwriting the entry's value keeps the address. An entry leaves the
//     cache only by eviction, erase(), pop_oldest(), clear() or destruction,
//     and once it has left nothing in the cache refers to it any more: a
//     later lookup of its key misses.
//
//  L5 Ownership. Each stored value is destroyed exactly once, when its entry
//     leaves the cache (pop_oldest() hands it to the caller instead).
//
//  L6 Copies and moves. A copy is a separate cache with the same capacity,
//     entries, values, recency order, evictions() count and hook; changing or
//     destroying either one never affects the other. A cache that has been
//     moved from is empty, has capacity 0, evictions() 0 and no hook, and
//     stays usable. Assigning a cache to itself, by copy or by move, changes
//     nothing.
template <typename K, typename V, typename Hash = std::hash<K>>
class LruCache {
public:
    using Hook = std::function<void(const K&, const V&)>;

    explicit LruCache(std::size_t capacity) : cap_(capacity) {}

    LruCache(const LruCache&) = default;
    LruCache(LruCache&&) noexcept = default;
    LruCache& operator=(const LruCache&) = default;
    LruCache& operator=(LruCache&&) noexcept = default;
    ~LruCache() = default;

    // Stores value under key (see L1, L2) and returns a pointer to the stored
    // value, or nullptr when nothing was stored.
    V* put(const K& key, V value) {
        if (!order_.empty() && order_.size() >= cap_) evict_one();
        auto it = index_.find(key);
        if (it != index_.end()) {
            it->second->value = std::move(value);
            return &it->second->value;
        }
        order_.push_front(Entry{key, std::move(value)});
        index_[key] = order_.begin();
        return &order_.front().value;
    }

    // The stored value for key, or nullptr. A hit makes key the most recent.
    V* get(const K& key) {
        auto it = index_.find(key);
        if (it == index_.end()) return nullptr;
        touch(it);
        return &it->second->value;
    }

    // The stored value for key, or nullptr, without touching the order.
    const V* peek(const K& key) const {
        auto it = index_.find(key);
        return it == index_.end() ? nullptr : &it->second->value;
    }

    bool contains(const K& key) const { return index_.find(key) != index_.end(); }

    // Removes key. Returns false when it was not present.
    bool erase(const K& key) {
        auto it = index_.find(key);
        if (it == index_.end()) return false;
        order_.erase(it->second);
        index_.erase(it);
        return true;
    }

    // Removes the least recently used entry and returns its key and value,
    // or nothing when the cache is empty.
    std::optional<std::pair<K, V>> pop_oldest() {
        if (order_.empty()) return std::nullopt;
        Entry& last = order_.back();
        std::pair<K, V> out(last.key, std::move(last.value));
        order_.pop_back();
        index_.erase(last.key);
        return out;
    }

    void set_capacity(std::size_t capacity) {
        cap_ = capacity;
        while (order_.size() > cap_) {
            order_.pop_back();
            ++evictions_;
        }
    }

    void set_hook(Hook hook) { hook_ = std::move(hook); }

    void clear() {
        index_.clear();
        order_.clear();
    }

    std::size_t size() const { return index_.size(); }
    std::size_t capacity() const { return cap_; }
    std::size_t evictions() const { return evictions_; }

    // Keys from most to least recently used.
    std::vector<K> keys() const {
        std::vector<K> out;
        for (const Entry& e : order_) out.push_back(e.key);
        return out;
    }

private:
    struct Entry {
        K key;
        V value;
    };
    using List = std::list<Entry>;
    using Index = std::unordered_map<K, typename List::iterator, Hash>;

    void touch(typename Index::iterator it) {
        order_.push_front(std::move(*it->second));
        order_.erase(it->second);
        it->second = order_.begin();
    }

    void evict_one() {
        Entry& last = order_.back();
        ++evictions_;
        if (hook_) hook_(last.key, last.value);
        index_.erase(last.key);
        order_.pop_back();
    }

    std::size_t cap_;
    List order_;  // most recently used first
    Index index_;
    std::size_t evictions_ = 0;
    Hook hook_;
};

