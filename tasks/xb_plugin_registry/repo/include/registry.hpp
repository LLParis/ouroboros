#pragma once
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "filter.hpp"

namespace flt {

// One registered filter. `name` is the canonical name (see Registry).
struct Entry {
    std::string name;
    int priority = 0;
    Factory make = nullptr;
};

// A table of filters by name.
//
// Names. A valid name is one or more characters, each a letter, a digit, '_' or '-'.
// Names do not distinguish upper and lower case: "Upper", "UPPER" and "upper" are the
// same name everywhere a name is accepted. The canonical form of a name is all lower
// case, and that is the form the registry hands out (Entry::name, names()).
class Registry {
public:
    // Adds a filter. Returns false and changes nothing when the name is not valid, when
    // the name is already taken, or when `make` is null. The first filter added under a
    // name keeps it.
    bool add(const std::string& name, int priority, Factory make);

    // Removes the filter with that name. Returns whether there was one.
    bool remove(const std::string& name);

    // The entry with that name, or nullptr. The pointer stays good until that entry is
    // removed, whatever else is added or removed.
    const Entry* find(const std::string& name) const;

    // A new filter made by the entry with that name, or nullptr when there is none.
    std::unique_ptr<Filter> create(const std::string& name) const;

    // The canonical name of every entry, exactly once each: higher priority first, and
    // entries of equal priority in ascending name order.
    std::vector<std::string> names() const;

    std::size_t size() const { return entries_.size(); }

private:
    std::map<std::string, Entry> entries_;
};

// The one registry of the program. Every translation unit sees the same object. It may be
// used while the namespace-scope objects of any translation unit are being initialized,
// whatever order the object files are linked in, and it stays usable until main returns.
Registry& registry();

}  // namespace flt
