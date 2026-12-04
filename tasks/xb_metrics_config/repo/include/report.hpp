#pragma once
#include <string>

#include "series.hpp"
#include "store.hpp"

namespace metrics {

// The mean of all recorded values as a whole number: the whole number nearest to the
// exact mean, and when the exact mean lies halfway between two whole numbers, the one
// farther from zero (3.5 gives 4, -3.5 gives -4). 0 for a series without values.
long mean(const Series& series);

// largest minus smallest recorded value when the build tracks ranges, otherwise 0.
long spread(const Series& series);

// One line without a line break:
//
//     count=<count> sum=<sum> mean=<mean> low=<low> high=<high> recent=[<v>,<v>,...]
//
// The " low=<low> high=<high>" part is there exactly when the build tracks ranges.
// recent lists every slot in use, oldest first, separated by commas without spaces;
// a series without values gives "recent=[]".
std::string describe(const Series& series);

// One line per series, in ascending name order: "<name>: <describe>" and a '\n'.
// An empty store gives "".
std::string report(const Store& store);

}  // namespace metrics
