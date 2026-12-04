#include "report.hpp"

namespace metrics {

long mean(const Series& series) {
    if (series.count == 0) return 0;
    const long size = series.sum < 0 ? -series.sum : series.sum;
    const long rounded = (2 * size + series.count) / (2 * series.count);
    return series.sum < 0 ? -rounded : rounded;
}

long spread(const Series& series) {
#if METRICS_TRACK_RANGE
    return series.high - series.low;
#else
    (void)series;
    return 0;
#endif
}

std::string describe(const Series& series) {
    std::string out = "count=" + std::to_string(series.count);
    out += " sum=" + std::to_string(series.sum);
    out += " mean=" + std::to_string(mean(series));
#if METRICS_TRACK_RANGE
    out += " low=" + std::to_string(series.low);
    out += " high=" + std::to_string(series.high);
#endif
    out += " recent=[";
    for (long i = 0; i < recent_count(series); ++i) {
        if (i > 0) out += ",";
        out += std::to_string(series.recent[i]);
    }
    out += "]";
    return out;
}

std::string report(const Store& store) {
    std::string out;
    for (const std::string& name : store.names()) {
        out += name + ": " + describe(*store.find(name)) + "\n";
    }
    return out;
}

}  // namespace metrics
