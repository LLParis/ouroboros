#include "series.hpp"

#include <cstdio>
#include <stdexcept>

std::string two_decimals(double value) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.2f", value);
    return buf;
}

static void require_samples(std::size_t count) {
    if (count == 0) throw std::domain_error("the series has no samples");
}

template <typename T>
void Series<T>::add(const T& sample) {
    samples_.push_back(sample);
}

template <typename T>
std::size_t Series<T>::count() const {
    return samples_.size();
}

template <typename T>
const T& Series<T>::at(std::size_t i) const {
    return samples_.at(i);
}

template <typename T>
double Series<T>::mean() const {
    require_samples(samples_.size());
    double sum = 0.0;
    for (const T& sample : samples_) sum += static_cast<double>(sample);
    return sum / static_cast<double>(samples_.size());
}

template <>
double Series<std::string>::mean() const {
    require_samples(samples_.size());
    double sum = 0.0;
    for (const std::string& sample : samples_) sum += static_cast<double>(sample.size());
    return sum / static_cast<double>(samples_.size());
}

template <typename T>
const T& Series<T>::largest() const {
    require_samples(samples_.size());
    std::size_t best = 0;
    for (std::size_t i = 1; i < samples_.size(); ++i) {
        if (samples_[best] < samples_[i]) best = i;
    }
    return samples_[best];
}

template <typename T>
template <typename U>
Series<U> Series<T>::as() const {
    Series<U> out;
    for (const T& sample : samples_) out.add(static_cast<U>(sample));
    return out;
}

template <typename T>
std::string Series<T>::summary() const {
    if (samples_.empty()) return "no samples";
    return std::to_string(samples_.size()) + " samples, mean " + two_decimals(mean());
}
