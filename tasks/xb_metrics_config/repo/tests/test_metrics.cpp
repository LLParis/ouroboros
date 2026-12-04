#include <cstddef>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "store.hpp"
#include "report.hpp"
#include "limits.hpp"
#include "alert.hpp"

using metrics::Series;
using metrics::Store;

TEST(settings_agree_across_the_program) {
    CHECK_EQ(metrics::kBuiltHistory, METRICS_HISTORY);
    CHECK(metrics::history_matches());
    CHECK_EQ(metrics::kMaxSeries, 16);
    CHECK(metrics::kTracksRange);
}

TEST(record_counts_and_sums) {
    Store store;
    CHECK(store.record("latency", 5));
    CHECK(store.record("latency", 7));
    CHECK(store.record("errors", 1));
    CHECK_EQ(store.size(), std::size_t(2));
    CHECK_EQ(store.find("latency")->count, 2L);
    CHECK_EQ(store.find("latency")->sum, 12L);
    CHECK_EQ(store.find("errors")->sum, 1L);
}

TEST(range_is_tracked) {
    Store store;
    for (const long value : {5L, 3L, 9L, 4L}) store.record("latency", value);
    CHECK_EQ(store.find("latency")->low, 3L);
    CHECK_EQ(store.find("latency")->high, 9L);
    CHECK_EQ(metrics::spread(*store.find("latency")), 6L);
}

TEST(recent_keeps_the_newest_values) {
    Store store;
    for (long value = 1; value <= 6; ++value) store.record("queue", value);
    const Series* series = store.find("queue");
    CHECK_EQ(metrics::recent_count(*series), 4L);
    CHECK_EQ(series->recent[0], 3L);
    CHECK_EQ(series->recent[1], 4L);
    CHECK_EQ(series->recent[2], 5L);
    CHECK_EQ(series->recent[3], 6L);
}

TEST(missing_and_unnamed_series) {
    Store store;
    CHECK(store.find("nothing") == nullptr);
    CHECK(!store.record("", 1));
    CHECK(store.find("nothing") == nullptr);
    store.record("a", 1);
    CHECK(store.reset("a"));
    CHECK(!store.reset("a"));
    CHECK(store.find("a") == nullptr);
}

TEST(trend_over_the_window) {
    Store store;
    for (const long value : {10L, 12L, 20L, 21L, 30L}) store.record("load", value);
    CHECK_EQ(metrics::trend(*store.find("load")), 18L);
    CHECK_EQ(metrics::recent_sum(*store.find("load")), 83L);
    store.record("single", 4);
    CHECK_EQ(metrics::trend(*store.find("single")), 0L);
}

TEST(mean_and_describe) {
    Store store;
    for (const long value : {2L, 4L, 6L}) store.record("size", value);
    CHECK_EQ(metrics::mean(*store.find("size")), 4L);
    CHECK(metrics::describe(*store.find("size")) == "count=3 sum=12 mean=4 low=2 high=6 recent=[2,4,6]");
}

TEST(report_lists_series_by_name) {
    Store store;
    store.record("b", 2);
    store.record("a", 1);
    CHECK(metrics::report(store) ==
          "a: count=1 sum=1 mean=1 low=1 high=1 recent=[1]\n"
          "b: count=1 sum=2 mean=2 low=2 high=2 recent=[2]\n");
}

TEST(merge_and_alerts) {
    Store first;
    Store second;
    for (const long value : {4L, 8L, 6L}) first.record("load", value);
    for (const long value : {10L, 2L}) second.record("load", value);
    second.record("extra", 5);
    const Series both = metrics::merged(*first.find("load"), *second.find("load"));
    CHECK(metrics::describe(both) == "count=5 sum=30 mean=6 low=2 high=10 recent=[8,6,10,2]");
    CHECK(metrics::absorb(first, second));
    CHECK_EQ(first.size(), std::size_t(2));
    CHECK_EQ(first.find("load")->count, 5L);
    CHECK_EQ(first.find("extra")->sum, 5L);
    const std::vector<metrics::Rule> rules = {
        {"load", metrics::Check::kSumAbove, 29},
        {"extra", metrics::Check::kMeanAtLeast, 6},
        {"load", metrics::Check::kSpreadAbove, 7},
        {"gone", metrics::Check::kSumAbove, 0},
    };
    CHECK(metrics::firing(first, rules) == (std::vector<std::string>{"load", "load"}));
}

TEST_MAIN
