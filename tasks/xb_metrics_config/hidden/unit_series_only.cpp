#include "series.hpp"

long slots_with_only_series() { return static_cast<long>(sizeof(metrics::Series::recent) / sizeof(long)); }

long size_with_only_series() { return static_cast<long>(sizeof(metrics::Series)); }

bool range_with_only_series() {
    metrics::Series series;
    series.low = 3;
    series.high = 4;
    return metrics::kTracksRange && series.high - series.low == 1;
}
