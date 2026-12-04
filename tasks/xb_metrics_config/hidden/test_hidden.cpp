#include <cstddef>
#include <string>
#include <vector>

#include "limits.hpp"
#include "report.hpp"
#include "store.hpp"
#include "alert.hpp"
#include "mini_test.hpp"

using metrics::Series;
using metrics::Store;

long slots_with_only_series();
long size_with_only_series();
bool range_with_only_series();
std::string describe_with_only_report();
long trend_with_only_alert();

TEST(every_unit_agrees_on_the_series) {
    CHECK_EQ(slots_with_only_series(), 4L);
    CHECK_EQ(size_with_only_series(), static_cast<long>(sizeof(Series)));
    CHECK_EQ(sizeof(Series), sizeof(long) * 8);
    CHECK(range_with_only_series());
    CHECK_EQ(metrics::kBuiltHistory, 4);
    CHECK(metrics::history_matches());
    CHECK_EQ(trend_with_only_alert(), 30L);
    CHECK(describe_with_only_report() == "count=5 sum=55 mean=11 low=1 high=25 recent=[4,9,16,25]");
}

TEST(range_of_negative_values) {
    Store store;
    for (const long value : {-5L, -3L, -9L}) store.record("t", value);
    CHECK_EQ(store.find("t")->low, -9L);
    CHECK_EQ(store.find("t")->high, -3L);
    CHECK_EQ(metrics::spread(*store.find("t")), 6L);
    store.record("u", 7);
    CHECK_EQ(store.find("u")->low, 7L);
    CHECK_EQ(store.find("u")->high, 7L);
}

TEST(mean_goes_to_the_nearest_whole_number) {
    Store store;
    store.record("half", 3);
    store.record("half", 4);
    CHECK_EQ(metrics::mean(*store.find("half")), 4L);
    store.record("neg", -3);
    store.record("neg", -4);
    CHECK_EQ(metrics::mean(*store.find("neg")), -4L);
    for (const long value : {1L, 1L, 2L}) store.record("low", value);
    CHECK_EQ(metrics::mean(*store.find("low")), 1L);
    for (const long value : {1L, 2L, 2L}) store.record("up", value);
    CHECK_EQ(metrics::mean(*store.find("up")), 2L);
    for (const long value : {-1L, -2L, -2L}) store.record("down", value);
    CHECK_EQ(metrics::mean(*store.find("down")), -2L);
    CHECK_EQ(metrics::mean(Series{}), 0L);
    const std::vector<metrics::Rule> rules = {
        {"half", metrics::Check::kMeanAtLeast, 4},
        {"low", metrics::Check::kMeanAtLeast, 2},
        {"up", metrics::Check::kMeanAtLeast, 2},
        {"neg", metrics::Check::kMeanAtLeast, -3},
    };
    CHECK(metrics::firing(store, rules) == (std::vector<std::string>{"half", "up"}));
}

TEST(full_store_refuses_new_names_and_stays_as_it_was) {
    Store store;
    for (int i = 0; i < 16; ++i) CHECK(store.record("s" + std::to_string(i), i));
    CHECK(!store.record("one-more", 1));
    CHECK_EQ(store.size(), std::size_t(16));
    CHECK(store.find("one-more") == nullptr);
    CHECK_EQ(store.names().size(), std::size_t(16));
    CHECK(store.record("s3", 10));
    CHECK_EQ(store.find("s3")->sum, 13L);
    CHECK(store.reset("s0"));
    CHECK(store.record("one-more", 1));
    CHECK_EQ(store.size(), std::size_t(16));
}

TEST(refused_empty_name_leaves_no_trace) {
    Store store;
    CHECK(!store.record("", 5));
    CHECK_EQ(store.size(), std::size_t(0));
    CHECK(store.find("") == nullptr);
    CHECK(metrics::report(store) == "");
}

TEST(recent_window_slides) {
    Store store;
    store.record("w", 7);
    CHECK_EQ(metrics::recent_count(*store.find("w")), 1L);
    CHECK_EQ(store.find("w")->recent[0], 7L);
    CHECK_EQ(store.find("w")->recent[1], 0L);
    for (long value = 1; value <= 10; ++value) store.record("w", value);
    CHECK(metrics::describe(*store.find("w")) == "count=11 sum=62 mean=6 low=1 high=10 recent=[7,8,9,10]");
    CHECK_EQ(metrics::trend(*store.find("w")), 3L);
    CHECK_EQ(metrics::recent_sum(*store.find("w")), 34L);
}

TEST(merge_with_a_side_without_values) {
    Store store;
    for (const long value : {5L, 7L}) store.record("pos", value);
    for (const long value : {-5L, -3L, -9L}) store.record("neg", value);
    const Series empty;
    CHECK(metrics::describe(empty) == "count=0 sum=0 mean=0 low=0 high=0 recent=[]");
    CHECK(metrics::describe(metrics::merged(empty, *store.find("pos"))) ==
          "count=2 sum=12 mean=6 low=5 high=7 recent=[5,7]");
    CHECK(metrics::describe(metrics::merged(*store.find("neg"), empty)) ==
          "count=3 sum=-17 mean=-6 low=-9 high=-3 recent=[-5,-3,-9]");
    CHECK(metrics::describe(metrics::merged(empty, empty)) == "count=0 sum=0 mean=0 low=0 high=0 recent=[]");
    CHECK(metrics::describe(metrics::merged(*store.find("neg"), *store.find("pos"))) ==
          "count=5 sum=-5 mean=-1 low=-9 high=7 recent=[-3,-9,5,7]");
    const Series three = metrics::merged(*store.find("pos"), Series{1, 4, 4, 4, {4, 0, 0, 0}});
    CHECK_EQ(three.recent[2], 4L);
    CHECK_EQ(three.recent[3], 0L);
}

TEST(absorb_is_all_or_nothing) {
    Store into;
    Store from;
    for (int i = 0; i < 14; ++i) into.record("s" + std::to_string(i), i);
    from.record("s1", 100);
    from.record("new-a", 1);
    from.record("new-b", 2);
    from.record("new-c", 3);
    const std::string before = metrics::report(into);
    CHECK(!metrics::absorb(into, from));
    CHECK(metrics::report(into) == before);
    CHECK_EQ(into.size(), std::size_t(14));
    CHECK(from.reset("new-c"));
    CHECK(metrics::absorb(into, from));
    CHECK_EQ(into.size(), std::size_t(16));
    CHECK(metrics::describe(*into.find("s1")) == "count=2 sum=101 mean=51 low=1 high=100 recent=[1,100]");
    CHECK_EQ(into.find("new-b")->sum, 2L);
    Series series;
    series.count = 1;
    CHECK(!into.put("seventeen", series));
    CHECK(!into.put("", series));
    CHECK(into.put("s2", series));
    CHECK_EQ(into.find("s2")->sum, 0L);
    CHECK_EQ(into.size(), std::size_t(16));
}

TEST(reset_starts_from_nothing) {
    Store store;
    for (const long value : {50L, 60L, 70L}) store.record("r", value);
    const Series* other = (store.record("keep", 1), store.find("keep"));
    CHECK(store.reset("r"));
    CHECK(store.record("r", -2));
    CHECK(metrics::describe(*store.find("r")) == "count=1 sum=-2 mean=-2 low=-2 high=-2 recent=[-2]");
    CHECK(store.find("keep") == other);
    CHECK(metrics::report(store) ==
          "keep: count=1 sum=1 mean=1 low=1 high=1 recent=[1]\n"
          "r: count=1 sum=-2 mean=-2 low=-2 high=-2 recent=[-2]\n");
}

TEST_MAIN
