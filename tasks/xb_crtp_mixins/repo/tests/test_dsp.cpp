#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "mixins.hpp"
#include "ring.hpp"
#include "filters.hpp"
#include "chain.hpp"

using dsp::Ring;

TEST(ring_keeps_the_newest_values) {
    Ring<double> ring(3);
    CHECK(ring.empty());
    for (int i = 1; i <= 5; ++i) ring.push(i);
    CHECK(ring.full());
    CHECK_EQ(ring.size(), std::size_t(3));
    CHECK_EQ(ring.capacity(), std::size_t(3));
    CHECK(ring.values() == (std::vector<double>{3, 4, 5}));
    CHECK_EQ(ring.at(0), 3.0);
    CHECK_EQ(ring.at(2), 5.0);
}

TEST(ring_summaries) {
    Ring<double> ring(4);
    CHECK_EQ(ring.mean(), 0.0);
    CHECK(!ring.max());
    for (const double value : {2.0, 4.0, 9.0}) ring.push(value);
    CHECK_EQ(ring.mean(), 5.0);
    CHECK(ring.min() == 2.0);
    CHECK(ring.max() == 9.0);
}

TEST(rings_are_counted) {
    const long live = Ring<double>::live();
    const long total = Ring<double>::total();
    {
        Ring<double> first(2);
        Ring<double> second(3);
        CHECK_EQ(Ring<double>::live(), live + 2);
    }
    CHECK_EQ(Ring<double>::live(), live);
    CHECK_EQ(Ring<double>::total(), total + 2);
}

TEST(clamp_and_scale) {
    dsp::Clamp clamp(0, 10);
    CHECK_EQ(clamp.feed(-3), 0.0);
    CHECK_EQ(clamp.feed(4.5), 4.5);
    CHECK_EQ(clamp.feed(12), 10.0);
    CHECK_EQ(clamp.fed(), 3L);
    dsp::Scale scale(2.5);
    CHECK_EQ(scale.feed(4), 10.0);
}

TEST(smooth_is_a_moving_mean) {
    dsp::Smooth smooth(3);
    CHECK_EQ(smooth.feed(3), 3.0);
    CHECK_EQ(smooth.feed(6), 4.5);
    CHECK_EQ(smooth.feed(9), 6.0);
    CHECK_EQ(smooth.feed(12), 9.0);
    CHECK_EQ(smooth.window().size(), std::size_t(3));
}

TEST(both_ways_of_feeding) {
    dsp::Smooth smooth(2);
    CHECK(smooth.feed(std::vector<double>{2, 4, 8}) == (std::vector<double>{2, 3, 6}));
    CHECK_EQ(smooth.feed(10.0, 3), 10.0);
    CHECK_EQ(smooth.fed(), 6L);
    dsp::Scale scale(2);
    CHECK(scale.feed(std::vector<double>{1, 2}) == (std::vector<double>{2, 4}));
}

TEST(descriptions) {
    dsp::Clamp clamp(0, 10);
    dsp::Scale scale(2.5);
    dsp::Smooth smooth(3);
    CHECK(clamp.describe() == "clamp(0, 10)");
    CHECK(scale.describe() == "scale(2.5)");
    CHECK(smooth.describe() == "smooth(3)");
}

TEST(chain_runs_filters_in_order) {
    dsp::Chain chain;
    chain.add(std::make_unique<dsp::Scale>(2)).add(std::make_unique<dsp::Clamp>(0, 10));
    CHECK_EQ(chain.size(), std::size_t(2));
    CHECK_EQ(chain.feed(3), 6.0);
    CHECK_EQ(chain.feed(7), 10.0);
    CHECK(chain.feed(std::vector<double>{-1, 1}) == (std::vector<double>{0, 2}));
    CHECK_EQ(chain.fed_total(), 8L);
}

TEST(warm_up_and_filter_count) {
    const long live = dsp::Counted<dsp::Filter>::live();
    {
        dsp::Smooth smooth(2);
        CHECK_EQ(dsp::Counted<dsp::Filter>::live(), live + 1);
        CHECK(dsp::warm_up(smooth, 4, 5, {6, 8}) == (std::vector<double>{5, 7}));
    }
    CHECK_EQ(dsp::Counted<dsp::Filter>::live(), live);
}

TEST_MAIN
