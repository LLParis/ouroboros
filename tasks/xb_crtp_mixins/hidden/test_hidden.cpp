#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chain.hpp"
#include "client.hpp"
#include "filters.hpp"
#include "ring.hpp"
#include "mixins.hpp"
#include "mini_test.hpp"

using dsp::Ring;

TEST(copies_and_moves_are_counted) {
    const long live = Ring<int>::live();
    const long total = Ring<int>::total();
    {
        Ring<int> first(2);
        Ring<int> copy(first);
        CHECK_EQ(Ring<int>::live(), live + 2);
        Ring<int> moved(std::move(first));
        CHECK_EQ(Ring<int>::live(), live + 3);
        CHECK_EQ(Ring<int>::total(), total + 3);
        copy = moved;
        moved = Ring<int>(5);
        CHECK_EQ(Ring<int>::live(), live + 3);
        CHECK_EQ(Ring<int>::total(), total + 4);
    }
    CHECK_EQ(Ring<int>::live(), live);
    {
        std::vector<Ring<int>> many;
        for (int i = 0; i < 9; ++i) many.push_back(Ring<int>(1));
        CHECK_EQ(Ring<int>::live(), live + 9);
        many.pop_back();
        CHECK_EQ(Ring<int>::live(), live + 8);
    }
    CHECK_EQ(Ring<int>::live(), live);
}

TEST(each_class_has_its_own_counts) {
    const long ints = Ring<int>::live();
    const long doubles = Ring<double>::live();
    const long filters = dsp::Counted<dsp::Filter>::live();
    const long others = client::Other::live();
    {
        Ring<int> ring(1);
        const client::Tally tally;
        CHECK_EQ(Ring<int>::live(), ints + 1);
        CHECK_EQ(Ring<double>::live(), doubles);
        CHECK_EQ(dsp::Counted<dsp::Filter>::live(), filters);
        CHECK_EQ(client::Other::live(), others);
        dsp::Smooth smooth(4);
        CHECK_EQ(Ring<double>::live(), doubles + 1);
        CHECK_EQ(dsp::Counted<dsp::Filter>::live(), filters + 1);
        CHECK_EQ(Ring<int>::live(), ints + 1);
    }
    CHECK_EQ(Ring<double>::live(), doubles);
    CHECK_EQ(dsp::Counted<dsp::Filter>::live(), filters);
}

TEST(counts_are_shared_by_all_units) {
    const long live = client::Tally::live();
    const long total = client::Tally::total();
    CHECK_EQ(client::tallies_live_elsewhere(), live);
    CHECK_EQ(client::tallies_made_elsewhere(), total + 2);
    CHECK_EQ(client::Tally::total(), total + 2);
    CHECK_EQ(client::Tally::live(), live);
    CHECK(live >= 1);
}

TEST(mean_is_exact_for_whole_numbers) {
    Ring<int> ring(4);
    ring.push(1);
    ring.push(2);
    CHECK_EQ(ring.mean(), 1.5);
    ring.push(2);
    ring.push(2);
    CHECK_EQ(ring.mean(), 1.75);
    Ring<long> wide(2);
    wide.push(-1);
    wide.push(-2);
    CHECK_EQ(wide.mean(), -1.5);
    CHECK_EQ(client::Marks(std::vector<int>{3, 4}).mean(), 3.5);
    CHECK_EQ(client::Marks(std::vector<int>{}).mean(), 0.0);
    CHECK(client::Marks(std::vector<int>{7, 2, 5}).min() == 2.0);
    CHECK(client::Marks(std::vector<int>{7, 2, 5}).max() == 7.0);
}

TEST(extremes_of_negative_values) {
    Ring<double> ring(3);
    for (const double value : {-5.0, -2.0, -9.0}) ring.push(value);
    CHECK(ring.max() == -2.0);
    CHECK(ring.min() == -9.0);
    CHECK(client::Marks(std::vector<int>{-3}).max() == -3.0);
    CHECK(client::Marks(std::vector<int>{-3}).min() == -3.0);
    CHECK(client::Marks(std::vector<int>{4, 8}).min() == 4.0);
    CHECK(!client::Marks(std::vector<int>{}).min());
    CHECK(!client::Marks(std::vector<int>{}).max());
}

TEST(ring_of_capacity_zero) {
    Ring<int> ring(0);
    ring.push(1);
    ring.push(2);
    CHECK(ring.empty());
    CHECK(ring.full());
    CHECK(ring.values().empty());
    CHECK_EQ(ring.mean(), 0.0);
    CHECK(!ring.max());
}

TEST(ring_after_many_wraps) {
    Ring<int> ring(4);
    for (int i = 0; i < 4; ++i) ring.push(i);
    CHECK(ring.values() == (std::vector<int>{0, 1, 2, 3}));
    for (int i = 4; i < 103; ++i) ring.push(i);
    CHECK(ring.values() == (std::vector<int>{99, 100, 101, 102}));
    CHECK_EQ(ring.at(1), 100);
    CHECK_EQ(ring.mean(), 100.5);
    ring.clear();
    CHECK(ring.empty());
    CHECK_EQ(ring.capacity(), std::size_t(4));
    ring.push(7);
    ring.push(8);
    CHECK(ring.values() == (std::vector<int>{7, 8}));
    CHECK_EQ(ring.at(0), 7);
    CHECK(!ring.full());
    Ring<std::size_t> one(1);
    one.push(5);
    one.push(6);
    CHECK(one.values() == std::vector<std::size_t>{6});
}

TEST(descriptions_through_the_base) {
    dsp::Clamp clamp(-1.5, 1e6);
    dsp::Scale scale(0.25);
    dsp::Smooth smooth(12);
    const std::vector<const dsp::Filter*> all = {&clamp, &scale, &smooth};
    CHECK(all[0]->describe() == "clamp(-1.5, 1e+06)");
    CHECK(all[1]->describe() == "scale(0.25)");
    CHECK(all[2]->describe() == "smooth(12)");
    const dsp::Scale fixed(3);
    CHECK(fixed.describe() == "scale(3)");
    dsp::Chain chain;
    CHECK(chain.describe() == "");
    chain.add(std::make_unique<dsp::Scale>(2)).add(std::make_unique<dsp::Clamp>(0, 10));
    chain.add(std::make_unique<dsp::Smooth>(3));
    CHECK(chain.describe() == "scale(2) -> clamp(0, 10) -> smooth(3)");
}

TEST(reset_forgets_earlier_samples) {
    dsp::Smooth smooth(3);
    smooth.feed(100.0, 3);
    smooth.reset();
    CHECK_EQ(smooth.fed(), 0L);
    CHECK(smooth.window().empty());
    CHECK_EQ(smooth.feed(1), 1.0);
    CHECK_EQ(smooth.feed(2), 1.5);
    CHECK_EQ(smooth.fed(), 2L);
    dsp::Chain chain;
    chain.add(std::make_unique<dsp::Smooth>(2)).add(std::make_unique<dsp::Scale>(10));
    CHECK_EQ(chain.feed(50), 500.0);
    chain.reset();
    CHECK_EQ(chain.fed_total(), 0L);
    CHECK_EQ(chain.feed(1), 10.0);
    CHECK_EQ(chain.feed(3), 20.0);
    dsp::Filter& base = smooth;
    base.reset();
    CHECK_EQ(base.feed(8), 8.0);
}

TEST(every_filter_takes_both_ways_of_feeding) {
    dsp::Clamp clamp(0, 1);
    CHECK(clamp.feed(std::vector<double>{-1, 0.5, 2}) == (std::vector<double>{0, 0.5, 1}));
    CHECK_EQ(clamp.fed(), 3L);
    dsp::Smooth smooth(2);
    CHECK_EQ(smooth.feed(4.0), 4.0);
    CHECK_EQ(smooth.feed(8.0, 1), 6.0);
    CHECK_EQ(smooth.feed(0.0, 2), 0.0);
    CHECK(smooth.feed(std::vector<double>{}).empty());
    CHECK_EQ(smooth.fed(), 4L);
    dsp::Filter& base = smooth;
    CHECK(base.feed(std::vector<double>{2, 2}) == (std::vector<double>{1, 2}));
    CHECK(dsp::warm_up(smooth, 6, 2, {8, 0}) == (std::vector<double>{7, 4}));
}

TEST(filters_are_counted_as_one_class) {
    const long live = dsp::Counted<dsp::Filter>::live();
    const long total = dsp::Counted<dsp::Filter>::total();
    {
        dsp::Chain chain;
        chain.add(std::make_unique<dsp::Scale>(2)).add(std::make_unique<dsp::Clamp>(0, 1));
        const dsp::Clamp clamp(0, 5);
        const dsp::Clamp copy(clamp);
        CHECK_EQ(dsp::Counted<dsp::Filter>::live(), live + 4);
        CHECK(copy.describe() == "clamp(0, 5)");
    }
    CHECK_EQ(dsp::Counted<dsp::Filter>::live(), live);
    CHECK_EQ(dsp::Counted<dsp::Filter>::total(), total + 4);
}

TEST(smooth_window_follows_the_samples) {
    dsp::Smooth smooth(1);
    CHECK_EQ(smooth.feed(5), 5.0);
    CHECK_EQ(smooth.feed(9), 9.0);
    dsp::Smooth wide(4);
    CHECK(wide.feed(std::vector<double>{4, 0, 2, 2, 8}) == (std::vector<double>{4, 2, 2, 2, 3}));
    CHECK(wide.window().values() == (std::vector<double>{0, 2, 2, 8}));
    CHECK(wide.window().max() == 8.0);
    const dsp::Smooth copy(wide);
    CHECK(copy.window().values() == wide.window().values());
    CHECK_EQ(copy.fed(), 5L);
}

TEST_MAIN
