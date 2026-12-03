#pragma once
#include <cstddef>
#include <string>
#include <vector>

// The value with two decimals, as in "2.50".
std::string two_decimals(double value);

namespace series_detail {
// Throws std::domain_error when count is 0.
void require_samples(std::size_t count);
}  // namespace series_detail

// A growing list of samples with a few statistics.
//
// T may be any copyable type, including types defined by client code. largest() needs
// operator< on T. mean() and summary() need static_cast<double>(sample) to work, except
// in Series<std::string>, which is described at mean().
template <typename T>
class Series {
public:
    void add(const T& sample);
    std::size_t count() const;

    // Throws std::out_of_range unless i < count().
    const T& at(std::size_t i) const;

    // The mean of the samples. Throws std::domain_error when there are none.
    // In Series<std::string> this is the mean length of the strings.
    double mean() const;

    // The largest sample by operator<, the earliest one if several are equally large.
    // Throws std::domain_error when there are none.
    const T& largest() const;

    // The same samples in the same order, each converted with static_cast<U>.
    template <typename U>
    Series<U> as() const;

    // "<count> samples, mean <mean with two decimals>", or "no samples" when empty.
    std::string summary() const;

private:
    std::vector<T> samples_;
};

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
    series_detail::require_samples(samples_.size());
    double sum = 0.0;
    for (const T& sample : samples_) sum += static_cast<double>(sample);
    return sum / static_cast<double>(samples_.size());
}

template <>
inline double Series<std::string>::mean() const {
    series_detail::require_samples(samples_.size());
    double sum = 0.0;
    for (const std::string& sample : samples_) sum += static_cast<double>(sample.size());
    return sum / static_cast<double>(samples_.size());
}

template <typename T>
const T& Series<T>::largest() const {
    series_detail::require_samples(samples_.size());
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
