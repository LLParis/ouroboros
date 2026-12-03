#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "sensor.hpp"

TEST(probe_follows_its_feed) {
    auto feed = std::make_shared<Feed>();
    const Probe probe("boiler", feed);
    CHECK_EQ(probe.read(), 0.0);
    feed->level = 71.5;
    CHECK_EQ(probe.read(), 71.5);
    CHECK(probe.name() == "boiler");
    CHECK(probe.kind() == "probe");
}

TEST(fixed_has_the_plain_kind) {
    const Fixed fixed("offset", 2.0);
    CHECK_EQ(fixed.read(), 2.0);
    CHECK(fixed.kind() == "sensor");
}

TEST(scaled_multiplies) {
    auto feed = std::make_shared<Feed>();
    feed->level = 4.0;
    const Scaled scaled(std::make_unique<Probe>("tank", feed), 2.5);
    CHECK_EQ(scaled.read(), 10.0);
    CHECK(scaled.name() == "tank");
    CHECK(scaled.kind() == "scaled(probe)");
}

TEST(total_adds_its_parts) {
    Total total("sum");
    CHECK_EQ(total.read(), 0.0);
    total.add(std::make_unique<Fixed>("a", 1.5));
    total.add(std::make_unique<Fixed>("b", 2.0));
    CHECK_EQ(total.parts(), std::size_t(2));
    CHECK_EQ(total.read(), 3.5);
    CHECK(total.kind() == "total");
}

TEST(describe_line) {
    auto feed = std::make_shared<Feed>();
    feed->level = 71.5;
    const Probe probe("boiler", feed);
    CHECK(probe.describe() == "boiler [probe] = 71.5");
}

TEST(sensors_through_base_pointers) {
    auto feed = std::make_shared<Feed>();
    feed->level = 3.0;
    std::vector<std::unique_ptr<Sensor>> all;
    all.push_back(std::make_unique<Probe>("p", feed));
    all.push_back(std::make_unique<Fixed>("f", 1.0));
    all.push_back(std::make_unique<Scaled>(std::make_unique<Fixed>("g", 2.0), 3.0));
    double sum = 0.0;
    for (const auto& sensor : all) sum += sensor->read();
    CHECK_EQ(sum, 10.0);
    CHECK(all[2]->kind() == "scaled(sensor)");
}

TEST_MAIN
