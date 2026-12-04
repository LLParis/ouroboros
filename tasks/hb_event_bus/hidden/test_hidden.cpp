#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "bus.hpp"
#include "mini_test.hpp"
#include "recorder.hpp"
#include "scheduler.hpp"
#include "tally.hpp"

TEST(equal_priority_is_served_in_subscription_order) {
    Bus bus;
    std::string order;
    const Subscription a = bus.subscribe("go", [&](const Event&) { order += "a"; }, 3);
    const Subscription b = bus.subscribe("go", [&](const Event&) { order += "b"; }, 3);
    const Subscription c = bus.subscribe("*", [&](const Event&) { order += "c"; }, 3);
    const Subscription top = bus.subscribe("go", [&](const Event&) { order += "T"; }, 4);
    const Subscription d = bus.subscribe("go", [&](const Event&) { order += "d"; }, 3);
    const Subscription low = bus.subscribe("go", [&](const Event&) { order += "l"; });
    const Subscription low2 = bus.subscribe("go", [&](const Event&) { order += "m"; });
    bus.publish(Event{"go", 0});
    CHECK(order == "Tabcdlm");
}

TEST(a_prefix_pattern_needs_the_dot) {
    Bus bus;
    Recorder net(bus, "net.*");
    bus.publish(Event{"network.up", 1});
    bus.publish(Event{"net", 2});
    bus.publish(Event{"net.", 3});
    bus.publish(Event{"net.up", 4});
    bus.publish(Event{"subnet.up", 5});
    CHECK(net.joined() == "net.up=4");
    Recorder deep(bus, "a.b.*");
    bus.publish(Event{"a.b", 6});
    bus.publish(Event{"a.bc.d", 7});
    bus.publish(Event{"a.b.c.d", 8});
    CHECK(deep.joined() == "a.b.c.d=8");
    Recorder plain(bus, "x.y");
    bus.publish(Event{"x.y.z", 9});
    bus.publish(Event{"x.y", 10});
    CHECK(plain.joined() == "x.y=10");
}

TEST(events_published_by_handlers_wait_their_turn) {
    Bus bus;
    const Subscription chain =
        bus.subscribe("start", [&](const Event& e) { bus.publish(Event{"follow", e.value + 1}); }, 10);
    Recorder recorder(bus, "*");
    CHECK_EQ(bus.publish(Event{"start", 1}), std::size_t(2));
    CHECK(recorder.joined() == "start=1 follow=2");
}

TEST(waiting_events_keep_their_order_and_count_zero) {
    Bus bus;
    std::vector<std::size_t> counts;
    const Subscription fan = bus.subscribe("start", [&](const Event&) {
        counts.push_back(bus.publish(Event{"one", 1}));
        counts.push_back(bus.publish(Event{"two", 2}));
    }, 5);
    const Subscription more = bus.subscribe("one", [&](const Event&) { bus.publish(Event{"three", 3}); }, 5);
    Recorder recorder(bus, "*");
    bus.publish(Event{"start", 0});
    CHECK(recorder.joined() == "start=0 one=1 two=2 three=3");
    Tally tally(bus, "t*");
    Tally everything(bus, "*");
    bus.publish(Event{"t*", 4});
    bus.publish(Event{"two", 5});
    CHECK_EQ(tally.total(), 1);
    CHECK_EQ(everything.sum("two"), 5);
    CHECK(counts == (std::vector<std::size_t>{0, 0}));
    CHECK_EQ(bus.publish(Event{"two", 9}), std::size_t(2));
}

TEST(a_cancelled_subscription_misses_the_current_event) {
    Bus bus;
    int victim_calls = 0;
    Subscription victim;
    const Subscription killer = bus.subscribe("go", [&](const Event&) { victim.cancel(); }, 5);
    victim = bus.subscribe("go", [&](const Event&) { ++victim_calls; }, 1);
    int bystander_calls = 0;
    const Subscription bystander = bus.subscribe("go", [&](const Event&) { ++bystander_calls; }, 0);
    CHECK_EQ(bus.publish(Event{"go", 0}), std::size_t(2));
    CHECK_EQ(victim_calls, 0);
    CHECK_EQ(bystander_calls, 1);
    CHECK_EQ(bus.subscriber_count(), std::size_t(2));
}

TEST(a_handler_may_cancel_itself) {
    Bus bus;
    int calls = 0;
    Subscription once;
    once = bus.subscribe("go", [&](const Event&) {
        ++calls;
        once.cancel();
    });
    int after = 0;
    const Subscription other = bus.subscribe("go", [&](const Event&) { ++after; });
    bus.publish(Event{"go", 0});
    bus.publish(Event{"go", 0});
    CHECK_EQ(calls, 1);
    CHECK_EQ(after, 2);
}

TEST(a_new_subscription_waits_for_the_next_event) {
    Bus bus;
    std::vector<Subscription> made;
    int late_calls = 0;
    const Subscription maker = bus.subscribe("go", [&](const Event& e) {
        if (e.value == 1) made.push_back(bus.subscribe("go", [&](const Event&) { ++late_calls; }, -5));
    }, 5);
    CHECK_EQ(bus.publish(Event{"go", 1}), std::size_t(1));
    CHECK_EQ(late_calls, 0);
    CHECK_EQ(bus.publish(Event{"go", 2}), std::size_t(2));
    CHECK_EQ(late_calls, 1);
}

TEST(assigning_to_a_handle_ends_what_it_held) {
    Bus bus;
    int old_calls = 0;
    int new_calls = 0;
    Subscription handle = bus.subscribe("go", [&](const Event&) { ++old_calls; });
    handle = bus.subscribe("go", [&](const Event&) { ++new_calls; });
    CHECK_EQ(bus.subscriber_count(), std::size_t(1));
    bus.publish(Event{"go", 0});
    CHECK_EQ(old_calls, 0);
    CHECK_EQ(new_calls, 1);
    handle = Subscription();
    CHECK_EQ(bus.subscriber_count(), std::size_t(0));
    CHECK(!handle.active());
}

TEST(handles_may_outlive_their_bus) {
    Subscription survivor;
    {
        Bus bus;
        survivor = bus.subscribe("go", [](const Event&) {});
        CHECK(survivor.active());
    }
    CHECK(!survivor.active());
    survivor.cancel();
    Subscription moved(std::move(survivor));
    CHECK(!moved.active());
}

TEST(a_throwing_handler_leaves_a_working_bus) {
    Bus bus;
    const Subscription bomb = bus.subscribe("boom", [&](const Event&) {
        bus.publish(Event{"never", 1});
        throw std::runtime_error("handler failed");
    }, 5);
    Recorder recorder(bus, "*");
    bool threw = false;
    try {
        bus.publish(Event{"boom", 0});
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
    CHECK_EQ(bus.publish(Event{"calm", 2}), std::size_t(1));
    CHECK(recorder.joined() == "calm=2");
}

TEST(handlers_may_schedule_inside_the_span) {
    Bus bus;
    Scheduler clock(bus);
    std::vector<long> times;
    const Subscription ping = bus.subscribe("ping", [&](const Event&) {
        times.push_back(clock.now());
        clock.schedule(2, Event{"pong", 0});
    });
    const Subscription pong = bus.subscribe("pong", [&](const Event&) { times.push_back(clock.now()); });
    clock.schedule(3, Event{"ping", 0});
    clock.advance(10);
    CHECK(times == (std::vector<long>{3, 5}));
    CHECK_EQ(clock.pending(), std::size_t(0));
    CHECK_EQ(clock.now(), 10L);
}

TEST(a_repeating_timer_fires_every_period) {
    Bus bus;
    Scheduler clock(bus);
    std::vector<long> times;
    const Subscription tick = bus.subscribe("tick", [&](const Event&) {
        times.push_back(clock.now());
        clock.schedule(3, Event{"tick", 0});
    });
    clock.schedule(3, Event{"tick", 0});
    clock.schedule(7, Event{"other", 0});
    Recorder recorder(bus, "*");
    clock.advance(10);
    CHECK(times == (std::vector<long>{3, 6, 9}));
    CHECK(recorder.joined() == "tick=0 tick=0 other=0 tick=0");
    CHECK_EQ(clock.pending(), std::size_t(1));
    clock.advance(2);
    CHECK_EQ(times.size(), std::size_t(4));
}

TEST(events_due_together_keep_scheduling_order) {
    Bus bus;
    Scheduler clock(bus);
    Recorder recorder(bus, "*");
    clock.schedule(5, Event{"c", 1});
    clock.schedule(2, Event{"a", 2});
    clock.schedule(5, Event{"b", 3});
    clock.schedule(0, Event{"now", 4});
    clock.schedule(-4, Event{"past", 5});
    clock.schedule(5, Event{"a", 6});
    clock.advance(5);
    CHECK(recorder.joined() == "now=4 past=5 a=2 c=1 b=3 a=6");
    long seen = -1;
    const Subscription at = bus.subscribe("at", [&](const Event&) { seen = clock.now(); });
    clock.schedule(4, Event{"at", 0});
    clock.advance(9);
    CHECK_EQ(seen, 9L);
    CHECK_EQ(clock.now(), 14L);
}

TEST_MAIN
