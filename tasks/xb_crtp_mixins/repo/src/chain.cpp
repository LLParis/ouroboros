#include "chain.hpp"

#include <utility>

namespace dsp {

Chain& Chain::add(std::unique_ptr<Filter> filter) {
    filters_.push_back(std::move(filter));
    return *this;
}

double Chain::feed(double sample) {
    for (const auto& filter : filters_) sample = filter->feed(sample);
    return sample;
}

std::vector<double> Chain::feed(const std::vector<double>& samples) {
    std::vector<double> out = samples;
    for (const auto& filter : filters_) out = filter->feed(out);
    return out;
}

std::string Chain::describe() const {
    std::string out;
    for (const auto& filter : filters_) {
        if (!out.empty()) out += " -> ";
        out += filter->describe();
    }
    return out;
}

void Chain::reset() {
    for (const auto& filter : filters_) filter->reset();
}

long Chain::fed_total() const {
    long total = 0;
    for (const auto& filter : filters_) total += filter->fed();
    return total;
}

std::vector<double> warm_up(Smooth& smooth, double first, int repeat, const std::vector<double>& samples) {
    smooth.feed(first, repeat);
    return smooth.feed(samples);
}

}  // namespace dsp
