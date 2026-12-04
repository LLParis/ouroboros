#include "filters.hpp"

#include <cstdio>

namespace dsp {

namespace {

std::string number(double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%g", value);
    return buffer;
}

}  // namespace

Clamp::Clamp(double low, double high) : low_(low), high_(high) {}

std::string Clamp::describe() const { return "clamp(" + number(low_) + ", " + number(high_) + ")"; }

double Clamp::step(double sample) { return sample < low_ ? low_ : sample > high_ ? high_ : sample; }

Scale::Scale(double factor) : factor_(factor) {}

std::string Scale::describe() const { return "scale(" + number(factor_) + ")"; }

double Scale::step(double sample) { return sample * factor_; }

Smooth::Smooth(std::size_t window) : ring_(window) {}

double Smooth::feed(double sample, int times) {
    double last = 0.0;
    for (int i = 0; i < times; ++i) last = feed(sample);
    return last;
}

std::string Smooth::describe() const { return "smooth(" + number(static_cast<double>(ring_.capacity())) + ")"; }

void Smooth::reset() {
    Filter::reset();
    ring_.clear();
}

double Smooth::step(double sample) {
    ring_.push(sample);
    return ring_.mean();
}

}  // namespace dsp
