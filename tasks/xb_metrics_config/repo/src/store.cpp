// The store keeps a longer window than the default.
#define METRICS_HISTORY 8

#include "metrics_config.hpp"
#include "store.hpp"

#include <utility>

namespace metrics {

const int kBuiltHistory = METRICS_HISTORY;

const int kMaxSeries = 16;

bool Store::record(const std::string& name, long value) {
    Series& series = series_[name];
    if (name.empty() || static_cast<int>(series_.size()) > kMaxSeries) return false;
    series.count += 1;
    series.sum += value;
#if METRICS_TRACK_RANGE
    if (series.count == 1 || value < series.low) series.low = value;
    if (series.count == 1 || value > series.high) series.high = value;
#endif
    if (series.count <= METRICS_HISTORY) {
        series.recent[series.count - 1] = value;
    } else {
        for (int i = 1; i < METRICS_HISTORY; ++i) series.recent[i - 1] = series.recent[i];
        series.recent[METRICS_HISTORY - 1] = value;
    }
    return true;
}

const Series* Store::find(const std::string& name) const {
    const auto it = series_.find(name);
    return it == series_.end() ? nullptr : &it->second;
}

bool Store::put(const std::string& name, const Series& series) {
    const bool is_new = series_.count(name) == 0;
    if (name.empty() || (is_new && static_cast<int>(series_.size()) >= kMaxSeries)) return false;
    series_[name] = series;
    return true;
}

bool Store::reset(const std::string& name) { return series_.erase(name) > 0; }

std::vector<std::string> Store::names() const {
    std::vector<std::string> out;
    for (const auto& item : series_) out.push_back(item.first);
    return out;
}

Series merged(const Series& older, const Series& newer) {
    Series out;
    out.count = older.count + newer.count;
    out.sum = older.sum + newer.sum;
#if METRICS_TRACK_RANGE
    out.low = older.low < newer.low ? older.low : newer.low;
    out.high = older.high > newer.high ? older.high : newer.high;
#endif
    long joined[2 * METRICS_HISTORY] = {};
    long used = 0;
    for (long i = 0; i < recent_count(older); ++i) joined[used++] = older.recent[i];
    for (long i = 0; i < recent_count(newer); ++i) joined[used++] = newer.recent[i];
    const long skip = used > METRICS_HISTORY ? used - METRICS_HISTORY : 0;
    for (long i = skip; i < used; ++i) out.recent[i - skip] = joined[i];
    return out;
}

bool absorb(Store& into, const Store& from) {
    std::size_t fresh = 0;
    for (const std::string& name : from.names()) {
        if (into.find(name) == nullptr) ++fresh;
    }
    if (into.size() + fresh > static_cast<std::size_t>(kMaxSeries)) return false;
    for (const std::string& name : from.names()) {
        const Series* mine = into.find(name);
        const Series& theirs = *from.find(name);
        into.put(name, mine == nullptr ? theirs : merged(*mine, theirs));
    }
    return true;
}

}  // namespace metrics
