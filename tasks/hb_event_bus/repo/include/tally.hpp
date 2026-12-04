#pragma once
#include <map>
#include <string>
#include <vector>

#include "bus.hpp"

// Keeps, for every topic it is served, the number of events and the sum of
// their values.
class Tally {
public:
    Tally(Bus& bus, const std::string& pattern, int priority = 0);
    Tally(const Tally&) = delete;
    Tally& operator=(const Tally&) = delete;

    int count(const std::string& topic) const;
    int sum(const std::string& topic) const;

    // Events of all topics together.
    int total() const;

    // The topics seen so far, in alphabetical order.
    std::vector<std::string> topics() const;

    // One line per topic, in alphabetical order:
    // "<topic>: <count> events, sum <sum>\n".
    std::string report() const;

private:
    struct Entry {
        int count = 0;
        int sum = 0;
    };

    std::map<std::string, Entry> entries_;
    Subscription handle_;
};
