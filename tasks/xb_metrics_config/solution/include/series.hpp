#pragma once
#include "metrics_config.hpp"

namespace metrics {

// Everything the library remembers about the values recorded under one name.
//
// With METRICS_TRACK_RANGE off, a Series has no members `low` and `high` at all and is no
// larger than its other members need.
struct Series {
    long count = 0;  // how many values were recorded
    long sum = 0;    // their sum
#if METRICS_TRACK_RANGE
    long low = 0;   // the smallest value recorded; 0 while count is 0
    long high = 0;  // the largest value recorded; 0 while count is 0
#endif
    // The newest values, oldest first: recent[0 .. recent_count(series) - 1]. Slots past
    // that are 0.
    long recent[METRICS_HISTORY] = {};
};

// Whether this build tracks ranges.
inline constexpr bool kTracksRange = METRICS_TRACK_RANGE != 0;

// How many slots of series.recent are in use: every value while there are at most
// METRICS_HISTORY of them, METRICS_HISTORY after that.
inline long recent_count(const Series& series) {
    return series.count < METRICS_HISTORY ? series.count : METRICS_HISTORY;
}

}  // namespace metrics
