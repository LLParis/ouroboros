#pragma once
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <type_traits>
#include <vector>

namespace tally {

template <typename T>
const T& key_of(const T& value);

// ---------------------------------------------------------------------------
// Algorithms over a range of values (any container with begin(), end() and
// value_type). Keys follow the rules K1 to K5 in tally/keys.hpp.
//
//   A1  count_by_key(range) maps each key to the number of values in the
//       range with that key.
//   A2  group_by_key(range) maps each key to the values with that key, in
//       the order they appear in the range.
//   A3  distinct_keys(range) lists each key of the values once, in
//       increasing order.
// ---------------------------------------------------------------------------

template <typename Range>
auto count_by_key(const Range& range) {
    using Key = std::decay_t<decltype(key_of(*std::begin(range)))>;
    std::map<Key, std::size_t> counts;
    for (const auto& value : range) ++counts[key_of(value)];
    return counts;
}

template <typename Range>
auto group_by_key(const Range& range) {
    using Key = std::decay_t<decltype(key_of(*std::begin(range)))>;
    std::map<Key, std::vector<Range::value_type>> groups;
    for (const auto& value : range) groups[key_of(value)].push_back(value);
    return groups;
}

template <typename Range>
auto distinct_keys(const Range& range) {
    using Key = std::decay_t<decltype(tally::key_of(*std::begin(range)))>;
    std::vector<Key> keys;
    for (const auto& value : range) {
        Key key = tally::key_of(value);
        const auto at = std::lower_bound(keys.begin(), keys.end(), key);
        if (at == keys.end() || !(*at == key)) keys.insert(at, key);
    }
    return keys;
}

}  // namespace tally
