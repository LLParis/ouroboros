#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "series.hpp"

namespace metrics {

// Series by name.
class Store {
public:
    // Records one value under `name`, starting a new series when the name is new.
    //
    // Returns false, and leaves the store exactly as it was, when the name is empty, or
    // when the name is new and the store already holds kMaxSeries series. Otherwise
    // returns true and the series reflects the value: count, sum, the range members when
    // the build has them, and recent (see series.hpp).
    bool record(const std::string& name, long value);

    // The series recorded under `name`, or nullptr when there is none. The pointer stays
    // good while that series exists.
    const Series* find(const std::string& name) const;

    // Stores `series` under `name` in place of whatever was recorded there. It refuses,
    // returns false and changes nothing in the same cases as record().
    bool put(const std::string& name, const Series& series);

    // Forgets the series recorded under `name`. Returns whether there was one. A later
    // record() under the same name starts from nothing.
    bool reset(const std::string& name);

    // The names of all series in ascending order.
    std::vector<std::string> names() const;

    std::size_t size() const { return series_.size(); }

private:
    std::map<std::string, Series> series_;
};

// The series that stands for everything in `older` followed by everything in `newer`.
//
//   * count and sum cover both sides.
//   * When the build tracks ranges, low and high are the smallest and largest value
//     recorded on either side. A side without values says nothing about the range; when
//     both sides are without values the result is a series without values.
//   * recent is what a series would remember after older's remembered values followed
//     by newer's remembered values: the newest of them, as many as fit, oldest first,
//     and 0 in the slots that are not in use.
Series merged(const Series& older, const Series& newer);

// Merges every series of `from` into `into`: a name both stores have becomes
// merged(the series of into, the series of from); a name only `from` has is copied.
// All or nothing: when `into` would end up with more than kMaxSeries series, returns
// false and `into` is exactly what it was. Otherwise returns true.
bool absorb(Store& into, const Store& from);

}  // namespace metrics
