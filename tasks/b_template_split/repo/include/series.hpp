#pragma once
#include <cstddef>
#include <string>
#include <vector>

// The value with two decimals, as in "2.50".
std::string two_decimals(double value);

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
