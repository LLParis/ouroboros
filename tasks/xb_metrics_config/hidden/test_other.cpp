// Compiled, like the whole library, with METRICS_HISTORY=6 and METRICS_TRACK_RANGE=0.
#include <cstddef>
#include <string>

#include "report.hpp"
#include "alert.hpp"
#include "limits.hpp"
#include "mini_test.hpp"

using metrics::Series;
using metrics::Store;

template <class T>
constexpr bool has_low = requires(T t) { t.low; };
template <class T>
constexpr bool has_high = requires(T t) { t.high; };

TEST(other_settings_reach_every_unit) {
    CHECK_EQ(METRICS_HISTORY, 6);
    CHECK_EQ(metrics::kBuiltHistory, 6);
    CHECK(metrics::history_matches());
    CHECK(!metrics::kTracksRange);
}

TEST(other_series_has_no_range_members) {
    CHECK(!has_low<Series>);
    CHECK(!has_high<Series>);
    CHECK_EQ(sizeof(Series), sizeof(long) * 8);
}

TEST(other_window_holds_six) {
    Store store;
    for (long value = 1; value <= 9; ++value) store.record("w", value * 10);
    const Series* series = store.find("w");
    CHECK_EQ(metrics::recent_count(*series), 6L);
    CHECK_EQ(series->recent[0], 40L);
    CHECK_EQ(series->recent[5], 90L);
    CHECK_EQ(metrics::trend(*series), 50L);
    CHECK_EQ(metrics::recent_sum(*series), 390L);
    CHECK_EQ(metrics::spread(*series), 0L);
    store.record("v", 1);
    store.record("v", 2);
    CHECK(metrics::describe(metrics::merged(*store.find("v"), *series)) ==
          "count=11 sum=453 mean=41 recent=[40,50,60,70,80,90]");
    CHECK(metrics::describe(metrics::merged(*series, *store.find("v"))) ==
          "count=11 sum=453 mean=41 recent=[60,70,80,90,1,2]");
}

TEST(other_describe_follows_the_settings) {
    Store store;
    for (long value = 1; value <= 5; ++value) store.record("a", value);
    CHECK(metrics::describe(*store.find("a")) == "count=5 sum=15 mean=3 recent=[1,2,3,4,5]");
    for (long value = 6; value <= 8; ++value) store.record("a", value);
    CHECK(metrics::describe(*store.find("a")) == "count=8 sum=36 mean=5 recent=[3,4,5,6,7,8]");
    CHECK(metrics::report(store) == "a: count=8 sum=36 mean=5 recent=[3,4,5,6,7,8]\n");
}

TEST_MAIN
