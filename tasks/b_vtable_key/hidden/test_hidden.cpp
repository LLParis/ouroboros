#include <cstddef>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "sensor.hpp"

namespace client {
// Counts how often it was read; holds a token so tests can see it being released.
class Tracker : public Sensor {
public:
    Tracker(std::string name, std::shared_ptr<int> token, bool* gone)
        : Sensor(std::move(name)), token_(std::move(token)), gone_(gone) {}
    ~Tracker() { *gone_ = true; }
    double read() const override { return static_cast<double>(*token_); }

private:
    std::shared_ptr<int> token_;
    bool* gone_;
};
}  // namespace client

TEST(destroying_a_probe_releases_its_feed) {
    auto feed = std::make_shared<Feed>();
    {
        std::unique_ptr<Sensor> sensor = std::make_unique<Probe>("p", feed);
        CHECK_EQ(feed.use_count(), 2L);
    }
    CHECK_EQ(feed.use_count(), 1L);
}

TEST(destroying_a_scaled_sensor_destroys_the_inner_one) {
    auto feed = std::make_shared<Feed>();
    {
        std::unique_ptr<Sensor> sensor =
            std::make_unique<Scaled>(std::make_unique<Scaled>(std::make_unique<Probe>("p", feed), 2.0), 3.0);
        feed->level = 1.5;
        CHECK_EQ(sensor->read(), 9.0);
        CHECK_EQ(feed.use_count(), 2L);
    }
    CHECK_EQ(feed.use_count(), 1L);
}

TEST(destroying_a_total_destroys_every_part) {
    auto feed = std::make_shared<Feed>();
    {
        auto total = std::make_unique<Total>("t");
        for (int i = 0; i < 4; ++i) total->add(std::make_unique<Probe>("p" + std::to_string(i), feed));
        CHECK_EQ(feed.use_count(), 5L);
        std::unique_ptr<Sensor> as_sensor = std::move(total);
        CHECK_EQ(feed.use_count(), 5L);
    }
    CHECK_EQ(feed.use_count(), 1L);
}

TEST(client_class_is_destroyed_whole) {
    auto token = std::make_shared<int>(3);
    bool gone = false;
    {
        std::unique_ptr<Sensor> sensor = std::make_unique<client::Tracker>("mine", token, &gone);
        CHECK_EQ(sensor->read(), 3.0);
        CHECK(!gone);
    }
    CHECK(gone);
    CHECK_EQ(token.use_count(), 1L);
    bool inner_gone = false;
    {
        Total total("owner");
        total.add(std::make_unique<Scaled>(std::make_unique<client::Tracker>("in", token, &inner_gone), 2.0));
        CHECK_EQ(total.read(), 6.0);
    }
    CHECK(inner_gone);
    CHECK_EQ(token.use_count(), 1L);
}

TEST(client_class_has_the_plain_kind) {
    auto token = std::make_shared<int>(8);
    bool gone = false;
    const client::Tracker tracker("mine", token, &gone);
    const Sensor& sensor = tracker;
    CHECK(sensor.kind() == "sensor");
    CHECK(sensor.describe() == "mine [sensor] = 8.0");
}

TEST(nested_kinds_and_names) {
    auto feed = std::make_shared<Feed>();
    const Scaled twice(std::make_unique<Scaled>(std::make_unique<Probe>("deep", feed), 2.0), 2.0);
    CHECK(twice.kind() == "scaled(scaled(probe))");
    CHECK(twice.name() == "deep");
    CHECK(twice.inner().kind() == "scaled(probe)");
    auto total = std::make_unique<Total>("sum");
    total->add(std::make_unique<Fixed>("f", 1.25));
    const Scaled scaled_total(std::move(total), 4.0);
    CHECK(scaled_total.kind() == "scaled(total)");
    CHECK(scaled_total.name() == "sum");
    CHECK(scaled_total.describe() == "sum [scaled(total)] = 5.0");
}

TEST(describe_has_one_decimal) {
    CHECK(Fixed("x", 2.0).describe() == "x [sensor] = 2.0");
    CHECK(Fixed("y", 71.46).describe() == "y [sensor] = 71.5");
    CHECK(Fixed("z", -0.25).describe() == "z [sensor] = -0.2" || Fixed("z", -0.25).describe() == "z [sensor] = -0.3");
    CHECK(Total("none").describe() == "none [total] = 0.0");
}

TEST(real_class_is_known_at_run_time) {
    auto feed = std::make_shared<Feed>();
    std::unique_ptr<Sensor> sensor = std::make_unique<Scaled>(std::make_unique<Probe>("p", feed), 2.0);
    const Scaled* scaled = dynamic_cast<const Scaled*>(sensor.get());
    CHECK(scaled != nullptr);
    CHECK(dynamic_cast<const Total*>(sensor.get()) == nullptr);
    CHECK(dynamic_cast<const Probe*>(&scaled->inner()) != nullptr);
    CHECK(typeid(*sensor) == typeid(Scaled));
    CHECK(typeid(scaled->inner()) == typeid(Probe));
}

TEST_MAIN
