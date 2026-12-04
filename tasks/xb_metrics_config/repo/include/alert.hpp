#pragma once
#include <string>
#include <vector>

#include "store.hpp"

namespace metrics {

// The newest remembered value minus the oldest remembered value; 0 when fewer than two
// values are remembered.
long trend(const Series& series);

// The sum of the remembered values.
long recent_sum(const Series& series);

// Whether this file was compiled with the METRICS_HISTORY the rest of the library has.
bool history_matches();

enum class Check {
    kSumAbove,     // the sum is larger than the limit
    kMeanAtLeast,  // mean() is at least the limit
    kRising,       // trend() is larger than the limit
    kSpreadAbove,  // spread() is larger than the limit
};

struct Rule {
    std::string series;
    Check check;
    long limit;
};

// The series names of the rules that hold, in rule order. A rule about a series the store
// does not have never holds.
std::vector<std::string> firing(const Store& store, const std::vector<Rule>& rules);

}  // namespace metrics
