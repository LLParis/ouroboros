#pragma once
#include <cstddef>
#include <map>
#include <vector>

#include "tally/keys.hpp"

namespace tally {

// ---------------------------------------------------------------------------
// Store<T> is the base of the tally containers.
//
//   S1  A store holds the values added to it, in the order they were added.
//       limit() is the largest number of values it may hold.
//   S2  alias(from, to) makes every value whose key (K1) is `from` count as
//       a value whose key is `to`: values added before and after the call
//       alike. A later alias for the same `from` replaces the earlier one.
//       Aliases do not chain: each key is looked up in the table once.
//   S3  key_of(v) is the key of v with the aliases applied. Every operation
//       of a container built on a store that compares, counts, groups or
//       lists keys uses these keys.
//   S4  values_as<C>() is a container of type C holding the values in the
//       order they were added.
// ---------------------------------------------------------------------------
template <typename T>
class Store {
public:
    using value_type = T;
    using key_type = tally::key_type<T>;

    explicit Store(std::size_t limit) : limit_(limit) {}

    std::size_t limit() const { return limit_; }
    std::size_t size() const { return items_.size(); }

    void alias(const key_type& from, const key_type& to) { aliases_[from] = to; }

    key_type key_of(const T& value) const {
        key_type raw = tally::key(value);
        const auto it = aliases_.find(raw);
        return it == aliases_.end() ? raw : it->second;
    }

    template <typename C>
    C values_as() const {
        return C(items_.begin(), items_.end());
    }

protected:
    std::vector<T> items_;

private:
    std::size_t limit_;
    std::map<key_type, key_type> aliases_;
};

}  // namespace tally
