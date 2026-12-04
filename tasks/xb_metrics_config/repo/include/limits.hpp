#pragma once

namespace metrics {

// The value of METRICS_HISTORY that the library's own source files were compiled with.
// In a correctly built program it equals METRICS_HISTORY everywhere.
extern const int kBuiltHistory;

// The most series one Store holds.
extern const int kMaxSeries;

}  // namespace metrics
