#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "filter.hpp"
#include "filters.hpp"

namespace dsp {

// Filters in a row: the output of one is the sample of the next.
class Chain {
public:
    Chain& add(std::unique_ptr<Filter> filter);

    double feed(double sample);
    std::vector<double> feed(const std::vector<double>& samples);

    // The descriptions of the filters joined by " -> "; "" for an empty chain.
    std::string describe() const;

    // Resets every filter.
    void reset();

    std::size_t size() const { return filters_.size(); }

    // The sum of fed() over the filters.
    long fed_total() const;

private:
    std::vector<std::unique_ptr<Filter>> filters_;
};

// Feeds `first` `repeat` times and then every one of `samples` into the filter, and
// returns the outputs for `samples`.
std::vector<double> warm_up(Smooth& smooth, double first, int repeat, const std::vector<double>& samples);

}  // namespace dsp
