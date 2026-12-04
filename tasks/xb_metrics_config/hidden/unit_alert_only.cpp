#include "alert.hpp"

long trend_with_only_alert() {
    metrics::Series series;
    series.count = 9;
    for (int i = 0; i < METRICS_HISTORY; ++i) series.recent[i] = 10 * i;
    return metrics::trend(series);
}
