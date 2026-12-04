#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "bus.hpp"
#include "mini_test.hpp"
#include "recorder.hpp"
#include "scheduler.hpp"
#include "tally.hpp"

TEST(publish_reaches_matching_subscriptions) {
    Bus bus;
    int door = 0;
    int window = 0;
    const Subscription a = bus.subscribe("door.open", [&](const Event& e) { door += e.value; });
    const Subscription b = bus.subscribe("window.open", [&](const Event& e) { window += e.value; });
    CHECK_EQ(bus.publish(Event{"door.open", 5}), std::size_t(1));
    CHECK_EQ(bus.publish(Event{"door.open", 2}), std::size_t(1));
    CHECK_EQ(bus.publish(Event{"roof.open", 9}), std::size_t(0));
    CHECK_EQ(door, 7);
    CHECK_EQ(window, 0);
    CHECK_EQ(bus.subscriber_count(), std::size_t(2));
}

TEST(higher_priority_is_served_first) {
    Bus bus;
    std::string order;
    const Subscription low = bus.subscribe("go", [&](const Event&) { order += "low "; }, 1);
    const Subscription high = bus.subscribe("go", [&](const Event&) { order += "high "; }, 9);
    const Subscription mid = bus.subscribe("go", [&](const Event&) { order += "mid "; }, 5);
    CHECK_EQ(bus.publish(Event{"go", 0}), std::size_t(3));
    CHECK(order == "high mid low ");
}

TEST(wildcard_patterns) {
    Bus bus;
    Recorder net(bus, "net.*");
    Recorder all(bus, "*");
    bus.publish(Event{"net.up", 1});
    bus.publish(Event{"net.link.down", 2});
    bus.publish(Event{"disk.full", 3});
    CHECK(net.joined() == "net.up=1 net.link.down=2");
    CHECK(all.joined() == "net.up=1 net.link.down=2 disk.full=3");
}

TEST(dropping_a_handle_ends_the_subscription) {
    Bus bus;
    int calls = 0;
    {
        const Subscription scoped = bus.subscribe("t", [&](const Event&) { ++calls; });
        bus.publish(Event{"t", 0});
        CHECK_EQ(bus.subscriber_count(), std::size_t(1));
    }
    CHECK_EQ(bus.subscriber_count(), std::size_t(0));
    CHECK_EQ(bus.publish(Event{"t", 0}), std::size_t(0));
    CHECK_EQ(calls, 1);
}

TEST(cancel_and_active) {
    Bus bus;
    int calls = 0;
    Subscription handle = bus.subscribe("t", [&](const Event&) { ++calls; });
    CHECK(handle.active());
    handle.cancel();
    CHECK(!handle.active());
    handle.cancel();
    bus.publish(Event{"t", 0});
    CHECK_EQ(calls, 0);
    CHECK(!Subscription().active());
}

TEST(a_moved_handle_keeps_the_subscription) {
    Bus bus;
    int calls = 0;
    Subscription first = bus.subscribe("t", [&](const Event&) { ++calls; });
    Subscription second(std::move(first));
    CHECK(!first.active());
    CHECK(second.active());
    Subscription third;
    third = std::move(second);
    CHECK(third.active());
    bus.publish(Event{"t", 0});
    CHECK_EQ(calls, 1);
    CHECK_EQ(bus.subscriber_count(), std::size_t(1));
}

TEST(recorder_and_tally_listen) {
    Bus bus;
    Recorder recorder(bus, "a");
    Tally tally(bus, "*", 3);
    recorder.also("b");
    recorder.also("c.*");
    bus.publish(Event{"b", 2});
    bus.publish(Event{"c.x", 3});
    bus.publish(Event{"a", 1});
    bus.publish(Event{"d", 4});
    CHECK(recorder.joined() == "b=2 c.x=3 a=1");
    recorder.stop();
    bus.publish(Event{"a", 5});
    CHECK_EQ(recorder.lines().size(), std::size_t(3));
    CHECK_EQ(tally.count("a"), 2);
    CHECK_EQ(tally.sum("a"), 6);
    CHECK_EQ(tally.total(), 5);
    CHECK(tally.topics() == (std::vector<std::string>{"a", "b", "c.x", "d"}));
}

TEST(scheduler_publishes_in_time_order) {
    Bus bus;
    Scheduler clock(bus);
    Recorder recorder(bus, "*");
    clock.schedule(30, Event{"late", 3});
    clock.schedule(10, Event{"early", 1});
    clock.schedule(20, Event{"middle", 2});
    clock.advance(25);
    CHECK(recorder.joined() == "early=1 middle=2");
    CHECK_EQ(clock.pending(), std::size_t(1));
    clock.advance(5);
    CHECK(recorder.joined() == "early=1 middle=2 late=3");
}

TEST(scheduler_clock) {
    Bus bus;
    Scheduler clock(bus);
    CHECK_EQ(clock.now(), 0L);
    clock.advance(7);
    CHECK_EQ(clock.now(), 7L);
    long seen = -1;
    const Subscription handle = bus.subscribe("ring", [&](const Event&) { seen = clock.now(); });
    clock.schedule(3, Event{"ring", 0});
    clock.advance(10);
    CHECK_EQ(seen, 10L);
    CHECK_EQ(clock.now(), 17L);
    CHECK_EQ(clock.pending(), std::size_t(0));
}

TEST_MAIN
