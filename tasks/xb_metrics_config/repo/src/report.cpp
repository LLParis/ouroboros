#include "report.hpp"

namespace metrics {

long mean(const Series& series) {
    if (series.count == 0) return 0;
    return series.sum / series.count;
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
    for (long i = 0; i < 4 && i < series.count; ++i) {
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
