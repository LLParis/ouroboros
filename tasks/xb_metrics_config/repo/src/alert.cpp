#include "alert.hpp"

#include "limits.hpp"
#include "report.hpp"

namespace metrics {

long trend(const Series& series) {
    const long used = recent_count(series);
    if (used < 2) return 0;
    return series.recent[used - 1] - series.recent[0];
}

long recent_sum(const Series& series) {
    long total = 0;
    for (long i = 0; i < recent_count(series); ++i) total += series.recent[i];
    return total;
}

bool history_matches() { return kBuiltHistory == METRICS_HISTORY; }

namespace {

bool holds(const Series& series, const Rule& rule) {
    switch (rule.check) {
        case Check::kSumAbove:
            return series.sum > rule.limit;
        case Check::kMeanAtLeast:
            return mean(series) >= rule.limit;
        case Check::kRising:
            return trend(series) > rule.limit;
        case Check::kSpreadAbove:
            return spread(series) > rule.limit;
    }
    return false;
}

}  // namespace

std::vector<std::string> firing(const Store& store, const std::vector<Rule>& rules) {
    std::vector<std::string> out;
    for (const Rule& rule : rules) {
        const Series* series = store.find(rule.series);
        if (series != nullptr && holds(*series, rule)) out.push_back(rule.series);
    }
    return out;
}

}  // namespace metrics
