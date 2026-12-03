#include <string>
#include <vector>

#include "series.hpp"

double mean_length_elsewhere(const std::vector<std::string>& words) {
    Series<std::string> s;
    for (const std::string& word : words) s.add(word);
    return s.mean();
}

std::string summary_elsewhere(const std::vector<long>& values) {
    Series<long> s;
    for (long value : values) s.add(value);
    return s.summary();
}
