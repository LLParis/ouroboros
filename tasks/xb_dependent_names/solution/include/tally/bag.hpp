#pragma once
#include <cstddef>
#include <map>
#include <stdexcept>
#include <vector>

#include "tally/algo.hpp"
#include "tally/store.hpp"

namespace tally {

// ---------------------------------------------------------------------------
// Bag<T> counts the values added to it. It is a Store<T> (tally/store.hpp),
// and every key below is a key of S3.
//
//   B1  add(v) adds v and returns true. Once the bag holds limit() values it
//       adds nothing more and returns false.
//   B2  count(v) is the number of values in the bag whose key equals the key
//       of v.
//   B3  distinct() lists each key of the values in the bag once, in
//       increasing order.
//   B4  most_common() is the key that the most values in the bag have; of
//       several keys with equally many values, the smallest. It throws
//       std::logic_error when the bag is empty.
//   B5  values() lists the values in the order they were added.
// ---------------------------------------------------------------------------
template <typename T>
class Bag : public Store<T> {
public:
    using key_type = typename Store<T>::key_type;

    explicit Bag(std::size_t limit = 64) : Store<T>(limit) {}

    bool add(const T& value) {
        if (this->items_.size() >= this->limit()) return false;
        this->items_.push_back(value);
        return true;
    }

    std::size_t count(const T& value) const {
        const key_type wanted = this->key_of(value);
        std::size_t n = 0;
        for (const T& item : this->items_) {
            if (this->key_of(item) == wanted) ++n;
        }
        return n;
    }

    std::vector<key_type> distinct() const {
        std::map<key_type, bool> seen;
        for (const T& item : this->items_) seen[this->key_of(item)] = true;
        std::vector<key_type> keys;
        for (const auto& entry : seen) keys.push_back(entry.first);
        return keys;
    }

    key_type most_common() const {
        if (this->items_.empty()) throw std::logic_error("the bag is empty");
        std::map<key_type, std::size_t> counts;
        for (const T& item : this->items_) ++counts[this->key_of(item)];
        auto best = counts.begin();
        for (auto it = counts.begin(); it != counts.end(); ++it) {
            if (it->second > best->second) best = it;
        }
        return best->first;
    }

    std::vector<T> values() const { return this->template values_as<std::vector<T>>(); }
};

}  // namespace tally
