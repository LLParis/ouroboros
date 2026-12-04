#pragma once
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tally {

// Sums counts by name.
class Counter {
public:
    // Adds one line "name<sep>count", where <sep> is the setting SEPARATOR of config.def:
    // the name is the text before the first separator and is not empty; the count is the
    // decimal integer, possibly negative, that makes up all of the text after it. Adds the
    // count to the total of the name and returns true. Returns false and changes nothing
    // when the line is not of that form, or when the name is new and the Counter already
    // holds capacity() names.
    bool add_line(std::string_view line);

    // The most names one Counter holds: the setting MAX_ITEMS of config.def.
    std::size_t capacity() const { return max_names; }

    // How many names the Counter holds.
    std::size_t size() const { return totals_.size(); }

    // The total of the name; 0 for a name never added.
    long total(std::string_view name) const;

    // Every name with its total, names in ascending order.
    std::vector<std::pair<std::string, long>> rows() const;

private:
    static constexpr std::size_t max_names = 64;
    std::map<std::string, long, std::less<>> totals_;
};

}  // namespace tally
